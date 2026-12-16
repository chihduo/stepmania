import { Foot } from "footnotes/chart/stats/parity/ParityDataTypes"
import { checkMovement, planMovement } from "./movementPlanner"
import { measurePadDensity, pressRows, validatePadLimits } from "./padDensity"

// Check the exact notes with the ordinary Minimal effort route. The beam's own
// assignments cannot certify foot cadence, since the dancer may choose other feet.
export function checkPadChart(input, secondsFromBeat, beatFromSeconds, {limits, check = checkMovement, onProgress} = {}) {
  const bounds = validatePadLimits(limits)
  const plan = planMovement(input, secondsFromBeat, beatFromSeconds, {
    onProgress: onProgress && (fraction => onProgress(0.95 * fraction))
  })
  const movement = check(input, secondsFromBeat, beatFromSeconds, plan)
  const density = measurePadDensity(pressRows(input.notes), input.rate, bounds, note => {
    const part = plan.parity?.parityLabels.get(note.beat.toFixed(3) + "-" + note.col)
    if (part === Foot.LEFT_HEEL || part === Foot.LEFT_TOE) return 0
    if (part === Foot.RIGHT_HEEL || part === Foot.RIGHT_TOE) return 1
  })
  onProgress?.(1)
  return {...movement, density, valid: movement.valid && density.valid}
}
