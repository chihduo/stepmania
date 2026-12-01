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
  const options = {rules: [keepEveryRow], score: (row,hits) => api.scorePadEdit(row,hits)}
  const made = api.convertPad(input, seconds, beats, options)
  assert.ok(calls > 0)
  assert.equal(made.stats.total, 4)
  assert.equal(made.stats.dropped, 0)
  assert.ok(made.stats.changed > 0)
  const result = applyConversion(input, made)
  assert.ok(result.notes.every(n => n.beat !== 2.125 || n.col !== 0))
  assert.ok(api.checkMovement(result, seconds, beats).valid)
  assert.deepEqual(input, original)
  assert.deepEqual(api.convertPad(input, seconds, beats, options), made)
  assert.throws(() => api.convertPad(input, seconds, beats, {rules: []}), /No complete/)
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
