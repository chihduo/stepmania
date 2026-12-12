import { ParityInternals } from "footnotes/chart/stats/parity/ParityInternals"
import { STAGE_LAYOUTS } from "footnotes/chart/stats/parity/StageLayouts"
import { DancerStepPlan, sampleFoot } from "footnotes/gui/dancer/DancerMotion"
import { getDancerTiming } from "footnotes/gui/dancer/DancerFootwork"

// Hundreds of thousands of edges can have identical read-only scores.
// Match every component before sharing one, since distinct moves can tie.
// Limit the lookup table even on charts with continuously changing tempo.
function sharedEdgeCosts() {
  const byTotal = new Map()
  return costs => {
    const previous = byTotal.get(costs.TOTAL)
    if (previous) {
      const keys = Object.keys(costs)
      if (keys.length === Object.keys(previous).length && keys.every(key => Object.is(previous[key], costs[key])))
        return previous
    }
    if (byTotal.size >= 4096) byTotal.clear()
    byTotal.set(costs.TOTAL, costs)
    return costs
  }
}

// Both the renderer and chart conversion start with this exact, unforced footing.
export function planMovement(input, secondsFromBeat, beatFromSeconds, {style = "Minimal effort", moves, onProgress} = {}) {
  const { notes, rate } = input
  const layout = STAGE_LAYOUTS[input.layout]
  if (!layout) throw new Error("This pad layout is unsupported.")
  if (!notes.length || !(rate > 0) || !Number.isFinite(rate))
    throw new Error("A playable chart and a positive music rate are required.")
  const chart = { getNotedata: () => notes, getSecondsFromBeat: secondsFromBeat,
    getBeatFromSeconds: beatFromSeconds, stats: {} }
  const timing = getDancerTiming(chart, rate)
  const planner = new ParityInternals(input.layout, style, moves)
  planner.shareCost = sharedEdgeCosts()
  if (onProgress) {
    planner.onStateProgress = fraction => onProgress(0.20 * fraction)
    planner.onCostProgress = fraction => onProgress(0.20 + 0.30 * fraction)
    timing.onProgress = fraction => onProgress(0.50 + 0.50 * fraction)
  }
  chart.stats.parity = planner.compute(notes[0].beat, notes.at(-1).beat, notes, timing)
  return { chart, layout, timing, parity: chart.stats.parity }
}

function supports(foot, col) {
  return foot.contact && (foot.heel === col || foot.toe === col)
}

// Union of grounded intervals on each panel. A grounded pivot can carry the
// shared heel/toe across its swing, and the other foot can take over a hold.
function groundedIntervals(tracks, columns) {
  const intervals = Array.from({length: columns}, () => [])
  for (const track of tracks) {
    for (let i = 1; i < track.length; i++) {
      const hit = track[i], next = track[i + 1]
      for (const col of [hit.heel, hit.toe]) {
        if (col < 0) continue
        const pivot = next && next.pivot && (col === next.heel || col === next.toe)
        intervals[col].push([hit.second, next ? (pivot ? next.second : next.start) : Infinity])
      }
    }
  }
  return intervals.map(list => {
    const merged = []
    for (const [start, end] of list.sort((a, b) => a[0] - b[0])) {
      const last = merged.at(-1)
      if (last && start <= last[1] + 1e-6) last[1] = Math.max(last[1], end)
      else merged.push([start, end])
    }
    return merged
  })
}

// A fast-step list alone can also describe a partial or empty route.
export function checkMovement(input, secondsFromBeat, beatFromSeconds,
    prepared = planMovement(input, secondsFromBeat, beatFromSeconds)) {
  const { layout, timing, parity } = prepared
  const plan = new DancerStepPlan(parity, layout, timing)
  const intervals = groundedIntervals(plan.tracks, layout.columnCount)
  const missed = [], brokenHolds = [], mines = []
  const heldUntil = Array(layout.columnCount).fill(-Infinity)
  let playable = 0
  for (const note of input.notes) {
    if (note.fake || note.warped) continue
    const touches = plan.tracks.some(track => supports(sampleFoot(track, note.second, input.rate), note.col))
    if (note.type === "Mine") {
      if (touches) mines.push({beat: note.beat, col: note.col})
      continue
    }
    playable++
    // The dancer plans strikes and sustained contact. Lifts require a release,
    // and rolls require repeated strikes throughout their duration.
    if (note.type === "Roll" || note.type === "Lift" || note.beat <= heldUntil[note.col] ||
        !touches || !parity?.parityLabels.has(note.beat.toFixed(3) + "-" + note.col))
      missed.push({beat: note.beat, col: note.col})
    if (note.hold > 0) {
      heldUntil[note.col] = Math.max(heldUntil[note.col], note.beat + note.hold)
      const end = secondsFromBeat(note.beat + note.hold)
      if (!intervals[note.col].some(([a, b]) => a <= note.second + 1e-6 && b >= end - 1e-6))
        brokenHolds.push({beat: note.beat, col: note.col})
    }
  }
  const fast = plan.fastSteps.map(step => step.beat)
  return { valid: playable > 0 && !parity?.moveConflict && !fast.length && !missed.length &&
    !brokenHolds.length && !mines.length, fast, missed, brokenHolds, mines }
}
