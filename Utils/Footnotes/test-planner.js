// Run against the shipped bundle in Node and in StepMania's embedded QuickJS.
// The native test also supplies the original JavaScript planner as an oracle.
{
  const seconds = beat => beat * 0.375
  const beats = second => second / 0.375
  function checkChart(layout, rate, notes) {
    const input = { layout, rate, end: 3, notes: notes.map(n => ({ ...n })) }
    const rest = Footnotes.prepare(input, seconds, beats)
    const reference = globalThis.referenceFootnotes
    if (reference) {
      if (reference.prepare({ ...input, notes }, seconds, beats) !== rest)
        throw new Error(layout + " return-to-center timing differs")
      const times = [-1, ...notes.flatMap(n => [n.second - 0.06, n.second]), rest]
      for (const second of times) {
        const [frame, cue, warning] = Footnotes.sample(second)
        const [other, otherCue, otherWarning] = reference.sample(second)
        const bytes = new Uint8Array(frame), expected = new Uint8Array(other)
        if (cue !== otherCue || warning !== otherWarning || bytes.length !== expected.length ||
            !bytes.every((byte, i) => byte === expected[i]))
          throw new Error(layout + " differs from Footnotes at " + rate + "x, second " + second)
      }
    }
  }

  // Side jumps from Footnotes' Hard-chart regression. At 2x, switching the
  // Down tap at beat 2.5 to the left shoe gives the right shoe time to reach Right.
  const phrase = [[0, 3], [0.5, 0], [0.5, 3], [1.5, 0], [1.5, 1], [2.5, 1], [3, 3], [3.75, 0]]
  const taps = phrase.map(([beat, col]) => ({ beat, col, second: seconds(beat), type: "Tap" }))
  for (const rate of [1, 2, 3]) {
    checkChart("dance-single", rate, taps)
    const frame = new Float32Array(Footnotes.sample(seconds(2.5))[0])
    const downColor = 3 * 20 + 16 // Mesh 3 is Down. Its contact color identifies the shoe.
    const rightFoot = frame[downColor] > frame[downColor + 2]
    if (rightFoot !== (rate === 1)) throw new Error("Wrong foot on Down at " + rate + "x")
    const fast = [...new Set(taps.map(n => n.beat))].filter(beat =>
      Footnotes.sample(seconds(beat))[2].endsWith("beat " + beat))
    if (fast.join(",") !== (rate === 3 ? "0.5" : ""))
      throw new Error("Unexpected fast beats at " + rate + "x: " + fast)
  }

  if (globalThis.referenceFootnotes) {
    for (const [layout, lanes] of [["dance-double", 8], ["pump-single", 5], ["pump-double", 10]]) {
      const notes = [
        { beat: 0, col: 0, type: "Hold", hold: 1.75 },
        { beat: 0.5, col: 1, type: "Tap" },
        { beat: 1, col: 2, type: "Tap" },
        { beat: 1.5, col: 1, type: "Mine" },
        { beat: 2, col: lanes - 2, type: "Tap" },
        { beat: 2, col: lanes - 1, type: "Tap" },
        { beat: 2.25, col: 0, type: "Tap" },
      ].map(n => ({ ...n, second: seconds(n.beat) }))
      checkChart(layout, 1.5, notes)
    }
  }
}
