import assert from "node:assert/strict"
import fs from "node:fs"
import test from "node:test"
import vm from "node:vm"

const source = fs.readFileSync(new URL("../../Data/Footnotes/dancer.js", import.meta.url), "utf8")
function load() {
  const sandbox = vm.createContext({})
  vm.runInContext(source, sandbox)
  return sandbox.Footnotes
}

test("the dancer changes feet at higher rates to avoid fast steps", () => {
  const checks = fs.readFileSync(new URL("./test-planner.js", import.meta.url), "utf8")
  vm.runInNewContext(checks, { Footnotes: load() })
})

const seconds = beat => beat / 2
const beats = second => second * 2
function danceChart(notes, rate = 1) {
  return {layout: "dance-single", rate, notes: notes.map(([beat, col, type = "Tap", hold = 0]) =>
    ({beat, second: seconds(beat), col, type, hold}))}
}
function applyConversion(input, {assignment, normalized}) {
  const notes = input.notes.flatMap((source, i) => {
    if (assignment[i] < 0) return []
    const note = {...source, col: assignment[i]}
    if (normalized.includes(i)) note.type = source.type === "Roll" ? "Hold" : "Tap"
    return [note]
  })
  notes.sort((a,b) => a.beat-b.beat || a.col-b.col)
  return {...input, notes}
}

test("an already playable chart keeps every original note at the selected rate", () => {
  const api = load()
  const input = danceChart([[1,0,"Hold",2.5],[2,3],[5,3],[8,0]], 1.25)
  const original = structuredClone(input)
  const kept = api.convertPad(input, seconds, beats, {rules: []})
  assert.equal(kept.stats.kept, 4)
  assert.equal(kept.normalized.length, 0)
  assert.deepEqual(applyConversion(input, kept), original)
  assert.deepEqual(input, original)
  assert.ok(api.checkMovement(input, seconds, beats).valid)
})

test("a deterministic repair keeps the rhythm, honors custom rules, and is independently playable", () => {
  const api = load()
  const input = danceChart([[0,0],[2,0],[2,3],[2.125,1],[2.125,2],[4,3]])
  input.reserved = [[2.125,0]]
  const original = structuredClone(input)
  assert.ok(api.checkMovement(input, seconds, beats).fast.length > 0)
  let calls = 0
  // A repair policy can offer a jump, a single tap, or a different lane,
  // while forbidding removal of any rhythmic row.
  const keepEveryRow = (row, ctx) => {
    calls++
    return api.defaultPadRules.flatMap(rule => rule(row, ctx)).filter(hits => hits.length)
  }
  // Two rows here are just 62.5 ms apart. A policy that forbids dropping
  // a row can succeed only at explicitly relaxed press limits.
  assert.throws(() => api.convertPad(input, seconds, beats, {rules: [keepEveryRow]}), /press limits/)
  const options = {rules: [keepEveryRow], limits: {sustained: 16, burst: 20},
    score: (row,hits) => api.scorePadEdit(row,hits)}
  const made = api.convertPad(input, seconds, beats, options)
  assert.ok(calls > 0)
  assert.equal(made.stats.total, 4)
  assert.equal(made.stats.dropped, 0)
  assert.ok(made.stats.changed > 0)
  const result = applyConversion(input, made)
  assert.ok(result.notes.every(n => n.beat !== 2.125 || n.col !== 0))
  assert.ok(api.checkMovement(result, seconds, beats).valid)
  assert.deepEqual(input, original)
  const progress = []
  assert.deepEqual(api.convertPad(input, seconds, beats, {...options, onProgress: p => progress.push(p)}), made)
  assert.equal(progress[0], 0)
  assert.equal(progress.at(-1), 1)
  assert.ok(progress.every((p, i) => p >= 0 && p <= 1 && (!i || p >= progress[i - 1])))
  assert.ok(progress.some(p => p > 0 && p < 0.3)) // Rows during the original footing check.
  assert.ok(progress.some(p => p > 0.3 && p < 1)) // Repair passes.
  const failed = []
  assert.throws(() => api.convertPad(input, seconds, beats, {rules: [], onProgress: p => failed.push(p)}), /No complete/)
  assert.ok(failed.at(-1) < 1)
})

// Recompute every window directly, independent of the converter's rolling sweep.
function assertPressBounds(api, chart, limits, toSeconds = seconds, toBeats = beats) {
  const parity = api.planMovement(chart, toSeconds, toBeats).parity
  const notes = chart.notes.filter(n => !n.fake && !n.warped && ["Tap","Hold"].includes(n.type))
  const priorPanel = new Map(), priorFoot = new Map(), usedFeet = new Set()
  let previousBeat, previousTime = -Infinity
  for (const n of notes) {
    const time = n.second / chart.rate
    if (previousBeat !== n.beat) {
      assert.ok(time-previousTime >= 1/limits.burst - 1e-7)
      previousTime = time; previousBeat = n.beat; usedFeet.clear()
    }
    assert.ok(time-(priorPanel.get(n.col) ?? -Infinity) >= 1/limits.sustained - 1e-7)
    priorPanel.set(n.col, time)
    const part = parity.parityLabels.get(n.beat.toFixed(3) + "-" + n.col)
    assert.ok(part >= 1 && part <= 4)
    const foot = part <= 2 ? 0 : 1
    if (!usedFeet.has(foot)) {
      assert.ok(time-(priorFoot.get(foot) ?? -Infinity) >= 1/limits.sustained - 1e-7)
      priorFoot.set(foot, time); usedFeet.add(foot)
    }
    for (const [window,cap] of [[1,limits.burst],[4,4*limits.sustained]]) {
      const count = notes.filter(other => other.second <= n.second && (n.second-other.second)/chart.rate < window-1e-7).length
      assert.ok(count <= cap)
    }
  }
}

test("zero-fast jacks and alternating streams must meet the press limits", () => {
  const api = load()
  const limits = {sustained:4, burst:6}
  for (const [spacing, lanes] of [[0.08,[0]], [0.10,[0,3]], [0.20,[0,3]]]) {
    const chart = danceChart(Array.from({length:40}, (_,i) => [2*i*spacing, lanes[i%lanes.length]]))
    const original = structuredClone(chart)
    assert.ok(api.checkMovement(chart, seconds, beats).valid)
    const before = api.checkPadChart(chart, seconds, beats)
    assert.equal(before.valid, false)
    if (spacing === 0.20) {
      assert.equal(before.density.peakSecond, 5)
      assert.equal(before.density.peakFourSeconds, 20)
      assert.equal(before.density.repeatPairs.length, 0)
    }
    const made = api.convertPad(chart, seconds, beats)
    const result = applyConversion(chart, made)
    assert.ok(made.stats.dropped > 0)
    assert.ok(result.notes.length > 1)
    assertPressBounds(api, result, limits)
    assert.ok(api.checkPadChart(result, seconds, beats).valid)
    assert.equal(api.convertPad(result, seconds, beats).stats.dropped, 0)
    assert.deepEqual(chart, original)
  }
})

test("the game thins over-limit charts before planning footwork and verifies the result", () => {
  const api = load()
  const jumps = [[0,1], [0,2], [1,3], [2,3]]
  const input = danceChart(Array.from({length: 24}, (_, i) =>
    jumps[i % jumps.length].map(col => [i / 4, col])).flat())
  const {originalFast, ...reference} = api.convertPad(input, seconds, beats)
  assert.equal(originalFast, api.checkMovement(input, seconds, beats).fast.length)
  const checks = [], progress = []
  const converted = api.convertPad(input, seconds, beats, {
    countOriginalFast: false,
    onProgress: fraction => progress.push(fraction),
    check(chart, ...args) {
      checks.push(chart.notes.length)
      return api.checkMovement(chart, ...args)
    }
  })
  assert.ok(checks.length > 0 && checks.every(size => size < input.notes.length))
  assert.deepEqual({...converted}, reference)
  assert.equal(progress[0], 0)
  assert.equal(progress.at(-1), 1)
  assert.ok(progress.every((p, i) => !i || p >= progress[i - 1]))
  assert.ok(api.checkPadChart(applyConversion(input, converted), seconds, beats).valid)
})

test("a planted hold can overload the other foot even on two different panels", () => {
  const api = load()
  const chart = danceChart([[0,0,"Hold",4],[2,1],[2.4,3],[5,3]])
  const check = api.checkPadChart(chart, seconds, beats)
  assert.ok(api.checkMovement(chart, seconds, beats).valid)
  assert.equal(check.density.peakSecond, 2)
  assert.ok(api.checkPadChart(chart, seconds, beats, {limits:{sustained:5}}).valid)
  // The 200 ms gap is legal for alternating feet. The dancer uses the same
  // foot on Down and Right while the other foot sustains the hold on Left.
  assert.deepEqual(Array.from(check.density.repeatPairs, pair => Array.from(pair)), [[2,2.4]])
  assert.equal(check.valid, false)
  const result = applyConversion(chart, api.convertPad(chart, seconds, beats, {countOriginalFast: false}))
  assert.ok(result.notes.some(n => n.type === "Hold" && n.hold === 4))
  assertPressBounds(api, result, api.defaultPadLimits)
  assert.ok(api.checkPadChart(result, seconds, beats).valid)
})

test("jumps spend two presses in sliding windows across a second or measure boundary", () => {
  const api = load()
  const limits = {sustained:5, burst:4}
  // Three jumps straddle both the two-second mark and the next four-beat group.
  const input = danceChart([3.4,4,4.6].flatMap(b => [[b,0],[b,3]]))
  const check = api.checkPadChart(input, seconds, beats, {limits})
  assert.equal(check.density.peakSecond, 6)
  assert.equal(check.density.valid, false)
  const result = applyConversion(input, api.convertPad(input, seconds, beats, {limits}))
  assertPressBounds(api, result, limits)
  // Endpoints exactly one and four seconds apart belong to different windows.
  const exact = danceChart(Array.from({length:18}, (_,i) => [i/2, i%2 ? 3 : 0]))
  const boundary = api.checkPadChart(exact, seconds, beats, {limits:{sustained:4, burst:4}})
  assert.ok(boundary.valid)
  assert.equal(boundary.density.peakSecond, 4)
  assert.equal(boundary.density.peakFourSeconds, 16)
})

test("cadence uses actual playback time, counts hold heads once, and excludes hazards and fake steps", () => {
  const api = load()
  // A slow opening followed by a stop and a faster tempo.
  const sec = b => b/2 + (b>=2 ? 1 : 0) - Math.max(0,b-4)/4
  const beat = t => t<1 ? 2*t : t<2 ? 2 : t<3 ? 2*(t-1) : 4+4*(t-3)
  const chart = danceChart([[0,0,"Hold",3],[1,2,"Mine"],[1.5,1],[1.75,2],[4,3],[5,3]])
  chart.notes.forEach(n => {n.second = sec(n.beat)})
  chart.notes[2].fake = true; chart.notes[3].warped = true
  const normal = api.checkPadChart(chart, sec, beat)
  assert.ok(normal.density.valid)
  assert.equal(normal.density.peakFourSeconds, 3)
  const faster = {...chart, rate:1.25}
  const fast = api.checkPadChart(faster, sec, beat)
  assert.equal(fast.density.valid, false)
  const made = applyConversion(faster, api.convertPad(faster, sec, beat))
  assertPressBounds(api, made, api.defaultPadLimits, sec, beat)
  assert.ok(api.checkPadChart(made, sec, beat).valid)
})

test("two isolated mandatory jacks cannot bypass spacing even with an empty density window", () => {
  const api = load()
  const input = danceChart([[0,0],[0.1,0]])
  assert.ok(api.checkMovement(input, seconds, beats).valid)
  const check = api.checkPadChart(input, seconds, beats)
  assert.equal(check.density.peakSecond, 2)
  assert.equal(check.valid, false)
  // Both are preferred endpoints. When editable, a single retained strike is legal.
  assert.equal(api.convertPad(input, seconds, beats).stats.dropped, 1)
  input.notes.forEach(n => { n.locked = true })
  assert.throws(() => api.convertPad(input, seconds, beats), /press limits/)
  assert.throws(() => api.convertPad(input, seconds, beats, {limits:{burst:0,sustained:4}}), /press limits/i)
})

test("lifts and rolls become demonstrable taps and holds at their original timings", () => {
  const api = load()
  const input = danceChart([[1,0,"Lift"],[3,3,"Roll",2],[4,0],[8,3]])
  assert.equal(api.checkMovement(input, seconds, beats).valid, false)
  const conversion = api.convertPad(input, seconds, beats)
  assert.deepEqual(Array.from(conversion.normalized), [0,1])
  const result = applyConversion(input, conversion)
  assert.equal(result.notes[0].type, "Tap")
  assert.equal(result.notes[1].type, "Hold")
  assert.equal(result.notes[1].hold, 2)
  assert.equal(conversion.stats.changed, 2)
  assert.ok(api.checkMovement(result, seconds, beats).valid)
})

test("mine repair respects the policy and keeps an untouched mine on the same beat", () => {
  const api = load()
  const input = danceChart([[1,0,"Hold",3],[2,0,"Mine"],[2,1,"Mine"],[4,3],[6,0]])
  const check = api.checkMovement(input, seconds, beats)
  assert.deepEqual(Array.from(check.mines, n => [n.beat,n.col]), [[2,0]])
  const keepLanes = api.defaultPadRules.slice(0,1)
  assert.throws(() => api.convertPad(input, seconds, beats, {rules: keepLanes, removeMine: () => false}), /No complete/)
  const fixed = api.convertPad(input, seconds, beats, {rules: keepLanes})
  assert.equal(fixed.assignment[1], -1)
  assert.equal(fixed.assignment[2], 1)
  assert.ok(api.checkMovement(applyConversion(input, fixed), seconds, beats).valid)
})

test("a conflict involving locked notes cannot produce a partial or empty success", () => {
  const api = load()
  const input = danceChart([[0,0],[1,0],[1,1],[1,2],[4,3]])
  for (const note of input.notes) note.locked = true
  // Also exercise the failure path when the only candidates drop keyed notes.
  const singles = (row, ctx) => row.notes.flatMap(n => ctx.columns.map(col => [{note:n,col}]))
  input.notes[2].type = "Lift"
  input.notes.push({beat:4.02, second:2.01, col:0, type:"Tap", locked:true})
  input.notes.push({beat:4.02, second:2.01, col:1, type:"Tap", locked:true})
  assert.throws(() => api.convertPad(input, seconds, beats, {rules:[singles]}), /No complete/)
  assert.throws(() => api.convertPad({...input,layout:"pump-single"}, seconds, beats), /four-arrow/)
  assert.throws(() => api.convertPad(danceChart([[1,0,"Mine"]]), seconds, beats), /no playable/)
})

for (const [layout, lanes] of [["dance-single", 4], ["dance-double", 8], ["pump-single", 5], ["pump-double", 10]]) {
  test(layout + " draws its own pad, holds a panel across a stop, and returns home", () => {
    const api = load()
    // One second stop at beat 2 and a faster final tempo. The hold ends between rows.
    const seconds = beat => beat * .5 + (beat >= 2 ? 1 : 0) - Math.max(0, beat - 4) * .25
    const beats = s => s < 1 ? 2*s : s < 2 ? 2 : s < 3 ? 2*(s-1) : 4 + 4*(s-3)
    const notes = [
      {beat: 1, col: 0, type: "Hold", hold: 2.5},
      {beat: 2, col: lanes-1, type: "Tap"},
      {beat: 4, col: lanes-1, type: "Tap"},
      {beat: 6, col: 0, type: "Tap"},
    ].map(note => ({...note, second: seconds(note.beat)}))
    const queried = []
    const rest = api.prepare({layout, rate: 1, end: 4, notes}, b => { queried.push(b); return seconds(b) }, beats)
    assert.ok(queried.includes(3.5))
    assert.ok(rest > 4)
    const meshes = api.geometry()
    assert.equal(meshes.length, 28 + 2*lanes)
    for (const [vertices, indices] of meshes) {
      assert.ok(vertices.byteLength > 0 && vertices.byteLength % 36 === 0)
      assert.ok(indices.byteLength > 0 && indices.byteLength % 12 === 0)
    }
    const pose = second => {
      const [buffer, cue] = api.sample(second)
      const frame = Float32Array.from(new Float32Array(buffer))
      assert.equal(frame.length, 20 * meshes.length)
      assert.ok(frame.every(Number.isFinite))
      return {frame, cue}
    }
    const initial = pose(-2), held = pose(1.6), active = pose(2.05), final = pose(rest + 1)
    // The first mesh is the deck. Mesh 1 is the first panel and its material
    // color occupies floats 16..18 after its world matrix.
    assert.deepEqual(initial.frame.slice(0, 16), active.frame.slice(0, 16))
    assert.notDeepEqual(initial.frame.slice(36, 39), held.frame.slice(36, 39))
    assert.notDeepEqual(held.frame, active.frame)
    assert.deepEqual(held.frame, pose(1.6).frame)
    assert.equal(final.cue, "Face the screen")
    assert.deepEqual(initial.frame, final.frame)
  })
}
