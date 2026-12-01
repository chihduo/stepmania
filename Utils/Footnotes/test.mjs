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
