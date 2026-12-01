// Limits are measured on the playback clock. A jump spends one press per panel.
export const defaultPadLimits = Object.freeze({sustained: 4, burst: 6})
const pressTypes = new Set(["Tap", "Hold", "Roll", "Lift", "Attack"])
const sustainedWindow = 4
const epsilon = 1e-7 // Roundoff at an exact time boundary, in real seconds.

export function validatePadLimits({sustained = defaultPadLimits.sustained, burst = defaultPadLimits.burst} = {}) {
  if (![sustained, burst].every(n => Number.isSafeInteger(n) && n > 0) || !Number.isSafeInteger(sustained * sustainedWindow))
    throw new Error("Pad press limits must be positive whole numbers within the supported integer range.")
  return {sustained, burst}
}

export function isPanelPress(note) {
  return !note.fake && !note.warped && pressTypes.has(note.type)
}

export function pressRows(notes) {
  const rows = []
  for (const note of notes) {
    if (!isPanelPress(note)) continue
    let row = rows.at(-1)
    if (!row || row.beat !== note.beat) {
      row = {beat: note.beat, second: note.second, notes: []}
      rows.push(row)
    }
    row.notes.push(note)
  }
  return rows
}

export function tooSoon(elapsed, minimum) {
  return elapsed < minimum - epsilon
}

// Independent whole-chart sweep. Count each half-open window ending at a
// required row, including both panels of a jump but only the head of a hold.
export function measurePadDensity(rows, rate, limits, footFor = () => undefined) {
  const lastPanel = new Map(), lastFoot = new Map(), violations = [], repeatPairs = []
  let previous, shortStart = 0, longStart = 0, shortCount = 0, longCount = 0
  let peakSecond = 0, peakFourSeconds = 0
  for (const row of rows) {
    const time = row.second / rate
    if (!Number.isFinite(time) || (previous && row.second < previous.second))
      throw new Error("Pad chart rows must have finite, chronological playback times.")
    const conflicts = new Set(), feet = new Set()
    function checkGap(last, minimum) {
      if (last && tooSoon((row.second - last.second) / rate, minimum)) conflicts.add(last.beat)
    }
    checkGap(previous, 1 / limits.burst)
    previous = row
    for (const note of row.notes) {
      checkGap(lastPanel.get(note.col), 1 / limits.sustained)
      lastPanel.set(note.col, row)
      const foot = footFor(note)
      if (foot !== undefined) feet.add(foot)
    }
    for (const foot of feet) {
      checkGap(lastFoot.get(foot), 1 / limits.sustained)
      lastFoot.set(foot, row)
    }
    shortCount += row.notes.length
    longCount += row.notes.length
    while (!tooSoon(time - rows[shortStart].second / rate, 1)) shortCount -= rows[shortStart++].notes.length
    while (!tooSoon(time - rows[longStart].second / rate, sustainedWindow)) longCount -= rows[longStart++].notes.length
    peakSecond = Math.max(peakSecond, shortCount)
    peakFourSeconds = Math.max(peakFourSeconds, longCount)
    for (const beat of conflicts) repeatPairs.push([beat, row.beat])
    if (conflicts.size || shortCount > limits.burst || longCount > sustainedWindow * limits.sustained)
      violations.push(row.beat)
  }
  return {valid: !violations.length, violations, repeatPairs, peakSecond, peakFourSeconds}
}

// Reserve the mandatory heads first. Award the remaining capacity to rhythmic
// anchors and accented rows across the whole song before filling in chords.
// A new head can affect only windows within four seconds of its own time.
export function allocatePresses(rows, rate, limits, minGap, allowedCounts) {
  const buckets = new Map()
  const entries = rows.map(row => ({
    row, time: row.second / rate, counts: allowedCounts(row), used: 0
  }))

  function reserve(entry, count) {
    if (count === entry.used) return true
    const bucket = Math.floor(entry.time / sustainedWindow)
    const nearby = []
    for (let key = bucket - 1; key <= bucket + 1; key++) {
      for (const other of buckets.get(key) || []) {
        if (other === entry) continue
        const distance = Math.abs(other.time - entry.time)
        if (tooSoon(distance, minGap)) return false
        if (tooSoon(distance, sustainedWindow)) nearby.push(other)
      }
    }
    nearby.push({time: entry.time, used: count})
    nearby.sort((a,b) => a.time - b.time)
    for (const [span, cap] of [[1, limits.burst], [sustainedWindow, sustainedWindow * limits.sustained]]) {
      let start = 0, total = 0
      for (const event of nearby) {
        total += event.used
        while (!tooSoon(event.time - nearby[start].time, span)) total -= nearby[start++].used
        if (total > cap) return false
      }
    }
    if (!entry.used) {
      if (!buckets.has(bucket)) buckets.set(bucket, [])
      buckets.get(bucket).push(entry)
    }
    entry.used = count
    return true
  }

  for (const entry of entries) {
    if (!entry.counts.length || !reserve(entry, entry.counts[0])) return false
  }
  const ordered = entries.slice().sort((a,b) => Number(b.row.preferredAnchor) - Number(a.row.preferredAnchor) ||
    b.row.accent - a.row.accent || Number(b.row.notes.some(n => n.hold)) - Number(a.row.notes.some(n => n.hold)) ||
    a.time - b.time)
  function addOnset(entry) {
    const minimum = entry.counts.find(n => n > 0)
    if (!entry.used && minimum !== undefined) reserve(entry, minimum)
  }
  function completeChord(entry) {
    if (!entry.used) return
    for (const count of entry.counts) {
      if (count > entry.used && !reserve(entry, count)) break
    }
  }
  // Give the main pulse and its accented jumps priority over extra subdivisions.
  for (const entry of ordered) if (entry.row.preferredAnchor || entry.row.accent >= 3) addOnset(entry)
  for (const entry of ordered) if (entry.row.preferredAnchor) completeChord(entry)
  for (const entry of ordered) addOnset(entry)
  for (const entry of ordered) {
    completeChord(entry)
    entry.row.maxHeads = entry.used
    entry.row.anchor = entry.row.preferredAnchor && entry.used > 0
  }
  return true
}
