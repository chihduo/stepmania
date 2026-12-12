import { checkPadChart } from "./padVerification"
import { allocatePresses, isPanelPress, measurePadDensity, pressRows, tooSoon, validatePadLimits } from "./padDensity"
import { defaultPadRules, scorePadEdit, mayRemoveMine } from "./padRules"
import { FOOT_SPEED_LIMIT, MAX_DWELL_SECONDS, MAX_SWING_SECONDS, PANEL_SPACING, landingTravel } from "footnotes/gui/dancer/DancerFootwork"
import { STAGE_LAYOUTS } from "footnotes/chart/stats/parity/StageLayouts"

function progressRange(report, start, end) {
  if (!report) return
  report(start)
  return fraction => report(start + (end - start) * fraction)
}

function accent(beat) {
  if (Number.isInteger(beat / 4)) return 4
  if (Number.isInteger(beat)) return 3
  if (Number.isInteger(beat * 2)) return 2
  return 1
}

function chartRows(notes) {
  const rows = pressRows(notes), accents = new Map()
  for (const row of rows) {
    row.accent = accent(row.beat)
    const measure = Math.floor(row.beat / 4), strongest = accents.get(measure)
    if (!strongest || row.accent > strongest.accent) accents.set(measure, row)
  }
  for (const row of accents.values()) row.anchor = true
  if (rows.length) rows[0].anchor = rows.at(-1).anchor = true
  for (const row of rows) row.preferredAnchor = !!row.anchor
  return rows
}

function optionsFor(row, rules, context, editable) {
  const options = [], seen = new Set()
  for (const rule of editable ? rules : [r => [r.notes.map(note => ({note, col: note.col}))]]) {
    for (const hits of rule(row, context)) {
      if (hits.length > 2 || hits.length > row.maxHeads || (!hits.length && row.anchor)) continue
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
function arrange(rows, rules, context, editable, margin, width, onProgress) {
  const {rate, secondsFromBeat, points} = context
  const home = () => ({col: -1, time: -Infinity, hold: -Infinity})
  let beam = [{feet: [home(), home()], cost: 0, path: null}]
  for (const [i, row] of rows.entries()) {
    onProgress?.(i / rows.length)
    if (row.maxHeads === 0) continue
    const canEdit = row.maxHeads < row.notes.length || editable(row)
    const choices = optionsFor(row, rules, context, canEdit), best = new Map()
    for (const state of beam) for (const {hits, cost} of choices) {
      for (let first = 0; first < (hits.length ? 2 : 1); first++) {
        const feet = state.feet.slice()
        let effort = 0, ok = true
        for (let i = 0; i < hits.length; i++) {
          const side = (first + i) % 2, old = state.feet[side], other = state.feet[1-side]
          const {note, col} = hits[i]
          const repeatGap = 1 / context.limits.sustained
          if (tooSoon((row.second-old.time)/rate, repeatGap) ||
              (col === other.col && tooSoon((row.second-other.time)/rate, repeatGap))) { ok = false; break }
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
  onProgress?.(1)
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
  return new Set([...check.fast, ...check.density.violations, ...[...check.missed, ...check.brokenHolds, ...check.mines].map(n => n.beat)])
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
      const sample = materialize(local, copy)
      if (!sample.some(isPanelPress) || !verify(sample).valid) continue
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

// Reserve an upper bound per row. Any subset chosen by a repair rule still
// satisfies both rolling density windows and the global spacing requirement.
function planRhythm(rows, rules, context, minGap, onProgress) {
  for (const row of rows) {
    row.anchor = false
    row.maxHeads = row.notes.length
  }
  let counted = 0
  const allocated = allocatePresses(rows, context.rate, context.limits, minGap, row => {
    onProgress?.(0.5 * counted / rows.length)
    counted++
    const options = optionsFor(row, rules, context, true)
    return [...new Set(options.map(option => option.hits.length))].sort((a,b) => a-b)
  })
  if (!allocated) return null
  const chosen = []
  for (const [i, row] of rows.entries()) {
    onProgress?.(0.5 + 0.5 * i / rows.length)
    if (!row.maxHeads) continue
    // Regenerate only retained rows with the final anchors and head budgets.
    const best = optionsFor(row, rules, context, true)
      .sort((a,b) => b.hits.length - a.hits.length || a.cost-b.cost)[0]
    if (!best) return null
    chosen.push(...best.hits)
  }
  onProgress?.(1)
  return chosen.length ? chosen : null
}

// The Minimal effort route can differ from the beam's route. Keep alternating
// streams and thin only the repeat conflicts it actually reports before falling
// back to imposing the per-foot gap on every row.
function thinRepeats(assignment, checked, notes, rows, rules, context, removeMine, verify) {
  const byBeat = new Map(rows.map(row => [row.beat, row]))
  const dropCost = new Map()
  function cost(beat) {
    if (!dropCost.has(beat)) {
      const empty = optionsFor(byBeat.get(beat), rules, context, true).find(option => !option.hits.length)
      dropCost.set(beat, empty?.cost ?? Infinity)
    }
    return dropCost.get(beat)
  }
  for (let pass = 0; pass < 4 && checked.density.repeatPairs.length; pass++) {
    const drop = new Set()
    for (const [first, second] of checked.density.repeatPairs) {
      if (drop.has(first) || drop.has(second)) continue
      const beat = cost(first) < cost(second) ? first : second
      if (Number.isFinite(cost(beat))) drop.add(beat)
    }
    if (!drop.size) break
    for (const beat of drop) for (const note of byBeat.get(beat).notes) assignment[note.id] = -1
    if (!rows.some(row => row.notes.some(n => assignment[n.id] >= 0))) return false
    checked = resolveMines(notes, assignment, verify(materialize(notes, assignment)), removeMine, verify)
    if (checked.valid) return true
  }
  return polish(assignment, checked, notes, rows, rules, context, verify)
}

// Rules propose edits; the whole-chart verifier owns the movement and press limits.
export function convertPad(input, secondsFromBeat, beatFromSeconds,
    {rules = defaultPadRules, score = scorePadEdit, removeMine = mayRemoveMine,
      limits, check, width = 12, onProgress, countOriginalFast = true} = {}) {
  if (input.layout !== "dance-single") throw new Error("Pad conversion requires a four-arrow Dance Single chart.")
  limits = validatePadLimits(limits)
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
  const checkNotes = (notes, report) =>
    checkPadChart({...input, notes}, secondsFromBeat, beatFromSeconds, {limits, check, onProgress: report})
  // A panel or timing violation already mandates rhythm repair. The game
  // needs the verified result only, so avoid building the much larger source
  // movement graph unless a caller needs its fast-step count.
  const checkSource = countOriginalFast || measurePadDensity(rows, input.rate, limits).valid
  const sourceShare = 0.3
  const initial = checkSource ? checkNotes(notes, progressRange(onProgress, 0, sourceShare)) : undefined
  const original = notes.map(n => n.col)
  function result(assignment) {
    const converted = {assignment, normalized: [...normalized].filter(id => assignment[id] >= 0),
      stats: report(rows, assignment, normalized)}
    if (countOriginalFast) converted.originalFast = initial.fast.length
    onProgress?.(1)
    return converted
  }
  if (initial?.valid) return result(original)

  const blocked = new Map()
  const fixed = notes.filter(n => !isPanelPress(n))
  for (const [beat,col] of [...(input.reserved || []), ...fixed.map(n => [n.beat, n.col])]) {
    if (!blocked.has(beat)) blocked.set(beat, new Set())
    blocked.get(beat).add(col)
  }
  for (const row of rows) {
    row.blocked = blocked.get(row.beat) || new Set()
    row.maxHeads = row.notes.length
  }
  const layout = STAGE_LAYOUTS[input.layout].layout
  const points = layout.map(a => layout.map(b => Math.hypot(a.x-b.x, a.y-b.y) * PANEL_SPACING))
  const context = {rate: input.rate, secondsFromBeat, columns: [0, 1, 2, 3], points, score, limits}
  function place(chosen) {
    const assignment = notes.map(() => -1)
    for (const n of fixed) assignment[n.id] = n.col
    for (const {note,col} of chosen) assignment[note.id] = col
    return assignment
  }

  // If the unforced dancer repeatedly assigns nearby rows to the same foot,
  // the fallback spaces every row far enough apart for either foot to take it.
  const rowGap = 1 / limits.burst, repeatGap = 1 / limits.sustained
  const gaps = repeatGap > rowGap ? [rowGap, repeatGap] : [rowGap]
  const searches = [[0.42, 0.68], [Infinity, 0.85], [Infinity, 1.12]]
  const passesPerGap = searches.length + 2 // Rhythm, placement searches, and repeat repair.
  const passShare = (1 - sourceShare) / (gaps.length * passesPerGap)
  let nextWork
  function beginPass(index) {
    if (!onProgress) return
    // When the source already exceeds a press limit, the first rhythm
    // repair and its verification take the place of the source search.
    const start = !initial && index === 0 ? 0 : sourceShare + index * passShare
    const report = progressRange(onProgress, start, sourceShare + (index + 1) * passShare)
    let processed = 0
    // A repair may try more candidates. Each scan gets a slice proportional
    // to its size, with room left in this pass for further checks.
    nextWork = count => {
      const from = processed / (processed + notes.length)
      processed += count
      return progressRange(report, from, processed / (processed + notes.length))
    }
  }
  const verify = candidate => checkNotes(candidate, nextWork?.(candidate.length))
  for (const [gapIndex, gap] of gaps.entries()) {
    const firstPass = gapIndex * passesPerGap
    beginPass(firstPass)
    let seed = original.slice(), checked = initial
    if (!initial?.density.valid || gap > rowGap) {
      const rhythm = planRhythm(rows, rules, context, gap, nextWork?.(rows.length))
      if (!rhythm) continue
      seed = place(rhythm)
      checked = verify(materialize(notes, seed))
    }
    checked = resolveMines(notes, seed, checked, removeMine, verify)
    if (checked.valid) return result(seed)
    let closest = checked.density.repeatPairs.length ? {assignment: seed, checked} : null
    const issues = [...problemBeats(checked)].map(beat => secondsFromBeat(beat))
    for (const [i, [radius, margin]] of searches.entries()) {
      beginPass(firstPass + i + 1)
      const chosen = arrange(rows, rules, context,
        row => radius === Infinity || issues.some(t => Math.abs(t-row.second) <= radius*input.rate), margin, width, nextWork?.(rows.length))
      if (!chosen) continue
      const assignment = place(chosen)
      const candidate = resolveMines(notes, assignment, verify(materialize(notes, assignment)), removeMine, verify)
      if (candidate.valid) return result(assignment)
      const polished = assignment.slice()
      if (polish(polished, candidate, notes, rows, rules, context, verify)) return result(polished)
      const problems = problemBeats(candidate)
      if (candidate.density.repeatPairs.length && (!closest || problems.size < problemBeats(closest.checked).size))
        closest = {assignment, checked: candidate}
      for (const beat of problems) issues.push(secondsFromBeat(beat))
    }
    if (closest) {
      beginPass(firstPass + passesPerGap - 1)
      if (thinRepeats(closest.assignment, closest.checked, notes, rows, rules, context, removeMine, verify))
        return result(closest.assignment)
    }
  }
  throw new Error("No complete pad version meets the press limits and zero-fast-step requirement at this music rate.")
}
