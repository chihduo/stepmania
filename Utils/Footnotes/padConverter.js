import { checkMovement } from "./movementPlanner"
import { defaultPadRules, scorePadEdit, mayRemoveMine } from "./padRules"
import { FOOT_SPEED_LIMIT, MAX_DWELL_SECONDS, MAX_SWING_SECONDS, PANEL_SPACING, landingTravel } from "footnotes/gui/dancer/DancerFootwork"
import { STAGE_LAYOUTS } from "footnotes/chart/stats/parity/StageLayouts"

function accent(beat) {
  if (Number.isInteger(beat / 4)) return 4
  if (Number.isInteger(beat)) return 3
  if (Number.isInteger(beat * 2)) return 2
  return 1
}

function chartRows(notes) {
  const rows = [], accents = new Map()
  for (const note of notes) {
    if (note.fake || note.warped || note.type === "Mine") continue
    let row = rows.at(-1)
    if (!row || row.beat !== note.beat) {
      row = { beat: note.beat, second: note.second, notes: [], accent: accent(note.beat), anchor: false }
      rows.push(row)
      const measure = Math.floor(note.beat / 4), strongest = accents.get(measure)
      if (!strongest || row.accent > strongest.accent) accents.set(measure, row)
    }
    row.notes.push(note)
  }
  for (const row of accents.values()) row.anchor = true
  if (rows.length) rows[0].anchor = rows.at(-1).anchor = true
  return rows
}

function optionsFor(row, rules, context, editable) {
  const options = [], seen = new Set()
  for (const rule of editable ? rules : [r => [r.notes.map(note => ({note, col: note.col}))]]) {
    for (const hits of rule(row, context)) {
      if (hits.length > 2 || (!hits.length && row.anchor)) continue
      const sources = new Set(hits.map(h => h.note)), lanes = new Set(hits.map(h => h.col))
      if (sources.size !== hits.length || lanes.size !== hits.length ||
          hits.some(h => !row.notes.includes(h.note) || !context.columns.includes(h.col) || row.blocked.has(h.col))) continue
      if (row.notes.some(n => n.locked && !sources.has(n))) continue
      const key = hits.map(h => h.note.id + "/" + h.col).join(",")
      if (seen.has(key)) continue
      seen.add(key)
      const cost = context.score(row, hits)
      if (Number.isFinite(cost)) options.push({hits, cost})
    }
  }
  return options
}

// The beam proposes routes cheaply. Only checkMovement can certify one.
// Each shoe retains its lane, last contact time, and any outstanding hold.
function arrange(rows, rules, context, editable, margin, width) {
  const {rate, secondsFromBeat, points} = context
  const home = () => ({col: -1, time: -Infinity, hold: -Infinity})
  let beam = [{feet: [home(), home()], cost: 0, path: null}]
  for (const row of rows) {
    const canEdit = editable(row)
    const choices = optionsFor(row, rules, context, canEdit), best = new Map()
    for (const state of beam) for (const {hits, cost} of choices) {
      for (let first = 0; first < (hits.length ? 2 : 1); first++) {
        const feet = state.feet.slice()
        let effort = 0, ok = true
        for (let i = 0; i < hits.length; i++) {
          const side = (first + i) % 2, old = state.feet[side], other = state.feet[1-side]
          const {note, col} = hits[i]
          if (old.hold > row.second + 1e-6 || (col === other.col &&
              (hits.length === 1 || other.hold >= row.second - 1e-6))) { ok = false; break }
          const distance = old.col < 0 ? 0 : points[old.col][col]
          const dwell = Math.min(MAX_DWELL_SECONDS * rate, (row.second - old.time) * 0.2)
          const window = Math.min(MAX_SWING_SECONDS, (row.second - Math.max(old.time + dwell, old.hold, other.time)) / rate)
          const travel = landingTravel({jump: hits.length === 2, pivot: false}, distance * margin, window)
          if (canEdit && (window <= 0 || travel > FOOT_SPEED_LIMIT * window + 1e-8)) {ok = false; break}
          effort += distance * 0.45
          feet[side] = {col, time: row.second, hold: note.hold ? secondsFromBeat(note.beat + note.hold) : -Infinity}
        }
        if (!ok || (feet[0].col === 3 && feet[1].col === 0)) continue
        const total = state.cost + cost + effort
        const key = feet.map(f => [f.col, f.time, f.hold].join("/")).join("|")
        const prev = best.get(key)
        if (!prev || total < prev.cost)
          best.set(key, {feet, cost: total, path: {prev: state.path, hits}})
      }
    }
    beam = [...best.values()].sort((a,b) => a.cost - b.cost).slice(0, width)
    if (!beam.length) return null
  }
  const chosen = []
  for (let node = beam[0].path; node; node = node.prev) chosen.push(...node.hits)
  return chosen
}

function report(rows, assignment, normalized) {
  let dropped = 0, changed = 0, kept = 0
  for (const row of rows) {
    if (row.notes.every(n => assignment[n.id] < 0)) dropped++
    else if (row.notes.some(n => assignment[n.id] !== n.col || normalized.has(n.id))) changed++
    else kept++
  }
  return {total: rows.length, kept, changed, dropped}
}

function materialize(notes, assignment) {
  return notes.filter(n => assignment[n.id] >= 0).map(n => ({...n, col: assignment[n.id]}))
    .sort((a,b) => a.beat-b.beat || a.col-b.col)
}

function problemBeats(check) {
  return new Set([...check.fast, ...[...check.missed, ...check.brokenHolds, ...check.mines].map(n => n.beat)])
}

function mineKey(note) { return note.beat + "/" + note.col }

function resolveMines(notes, assignment, checked, removeMine, verify) {
  while (checked.mines.length) {
    const hits = new Set(checked.mines.map(mineKey))
    let changed = false
    for (const note of notes) {
      if (assignment[note.id] >= 0 && mayRemoveMine(note) && hits.has(mineKey(note)) && removeMine(note)) {
        assignment[note.id] = -1
        changed = true
      }
    }
    if (!changed) break
    checked = verify(materialize(notes, assignment))
  }
  return checked
}

function polish(assignment, checked, notes, rows, rules, context, verify) {
  const problems = problemBeats(checked)
  if (!problems.size || problems.size > 8) return false
  for (const problem of problems) {
    const center = rows.findIndex(row => row.beat === problem)
    if (center < 0) continue
    const local = notes.filter(n => Math.abs(n.second-rows[center].second) < 1.7*context.rate ||
      (n.hold && n.second <= rows[center].second && context.secondsFromBeat(n.beat+n.hold) >= rows[center].second))
    const alternatives = []
    for (const i of [center, center-1, center+1]) {
      const row = rows[i]
      if (!row) continue
      for (const option of optionsFor(row, rules, context, true)) {
        const copy = assignment.slice()
        for (const note of row.notes) copy[note.id] = -1
        for (const {note, col} of option.hits) copy[note.id] = col
        if (!row.notes.some(n => copy[n.id] !== assignment[n.id])) continue
        alternatives.push({copy, cost: option.cost + Math.abs(i-center)})
      }
    }
    let attempts = 0
    for (const {copy} of alternatives.sort((a,b) => a.cost-b.cost)) {
      if (!verify(materialize(local, copy)).valid) continue
      const result = verify(materialize(notes, copy))
      if (result.valid) {
        for (let i = 0; i < copy.length; i++) assignment[i] = copy[i]
        return true
      }
      if (problemBeats(result).size < problems.size) {
        for (let i=0; i<copy.length; i++) assignment[i]=copy[i]
        return polish(assignment, result, notes, rows, rules, context, verify)
      }
      if (++attempts >= 3) break
    }
  }
  return false
}

// Pass an ordered rules array (see padRules.js) and/or a compatible movement
// checker to extend the editor. Output maps each input note to its destination;
// -1 removes the whole note, including its tail. Beat times never change.
export function convertPad(input, secondsFromBeat, beatFromSeconds,
    {rules = defaultPadRules, score = scorePadEdit, removeMine = mayRemoveMine, check = checkMovement, width = 12} = {}) {
  if (input.layout !== "dance-single") throw new Error("Pad conversion requires a four-arrow Dance Single chart.")
  const normalized = new Set()
  const notes = input.notes.map((note, id) => {
    if (!note.fake && !note.warped && (note.type === "Lift" || note.type === "Roll")) {
      normalized.add(id)
      return {...note, id, type: note.type === "Lift" ? "Tap" : "Hold"}
    }
    return {...note, id}
  })
  const rows = chartRows(notes)
  if (!rows.length) throw new Error("This chart has no playable footwork.")
  const verify = notes => check({...input, notes}, secondsFromBeat, beatFromSeconds)
  const initial = verify(notes), original = notes.map(n => n.col)
  function result(assignment) {
    return {assignment, normalized: [...normalized].filter(id => assignment[id] >= 0),
      stats: report(rows, assignment, normalized), originalFast: initial.fast.length}
  }
  if (initial.valid) return result(original)
  const issues = [...problemBeats(initial)].map(beat => secondsFromBeat(beat))
  const blocked = new Map()
  for (const [beat, col] of input.reserved || []) {
    if (!blocked.has(beat)) blocked.set(beat, new Set())
    blocked.get(beat).add(col)
  }
  const mines = notes.filter(n => n.type === "Mine" || n.fake || n.warped)
  for (const n of mines) {
    if (!blocked.has(n.beat)) blocked.set(n.beat, new Set())
    blocked.get(n.beat).add(n.col)
  }
  for (const row of rows) row.blocked = blocked.get(row.beat) || new Set()
  const layout = STAGE_LAYOUTS[input.layout].layout
  const points = layout.map(a => layout.map(b => Math.hypot(a.x-b.x, a.y-b.y) * PANEL_SPACING))
  const context = {rate: input.rate, secondsFromBeat, columns: [0, 1, 2, 3], points, score}
  if (initial.mines.length && !initial.fast.length && !initial.missed.length && !initial.brokenHolds.length) {
    const placement = original.slice()
    if (resolveMines(notes, placement, initial, removeMine, verify).valid) return result(placement)
  }
  for (const [radius, margin] of [[0.42, 0.68], [Infinity, 0.85], [Infinity, 1.12]]) {
    const chosen = arrange(rows, rules, context,
      row => radius === Infinity || issues.some(t => Math.abs(t-row.second) <= radius*input.rate), margin, width)
    if (!chosen) continue
    const assignment = notes.map(() => -1)
    for (const n of mines) assignment[n.id] = n.col
    for (const {note, col} of chosen) assignment[note.id] = col
    const checked = resolveMines(notes, assignment, verify(materialize(notes, assignment)), removeMine, verify)
    if (checked.valid || polish(assignment, checked, notes, rows, rules, context, verify))
      return result(assignment)
    issues.push(...checked.fast.map(beat => secondsFromBeat(beat)))
  }
  throw new Error("No complete zero-fast-step pad version was found at this music rate.")
}
