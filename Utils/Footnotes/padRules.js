// A rule proposes an ordered list of source notes and target columns for a row.
// The search owns timing, collisions, holds and the final Footnotes check.
// Rules can be replaced or composed without changing the planner.
function keepRow(row) {
  return [row.notes.map(note => ({note, col: note.col}))]
}
function place(notes, columns, output, hits = []) {
  if (hits.length === notes.length) { output.push(hits); return }
  for (const col of columns) {
    if (!hits.some(hit => hit.col === col))
      place(notes, columns, output, [...hits, {note: notes[hits.length], col}])
  }
}
function reassignRow(row, {columns}) {
  const options = []
  if (row.notes.length <= 2) place(row.notes, columns, options)
  return options
}
function simplifyChord(row, {columns}) {
  const options = []
  if (row.notes.length > 1) {
    for (const note of row.notes) {
      for (const col of columns) options.push([{note, col}])
    }
    if (row.notes.length > 2) {
      for (let i = 0; i < row.notes.length; i++)
        for (const note of row.notes.slice(i + 1)) place([row.notes[i], note], columns, options)
    }
  }
  return options
}
function thinSubdivision(row) { return row.anchor ? [] : [[]] }

// Lower edit cost wins among proposals that the route search can reach.
export function scorePadEdit(row, hits) {
  let cost = hits.length ? 0 : 18 * row.accent
  for (const note of row.notes) {
    const hit = hits.find(h => h.note === note)
    if (!hit) cost += (note.hold ? 18 : 5) * row.accent
    else if (hit.col !== note.col) cost += 2 + row.accent * 0.4
  }
  return cost
}

export function mayRemoveMine(note) {
  return note.type === "Mine" && !note.locked && !note.fake && !note.warped
}

export const defaultPadRules = [keepRow, reassignRow, simplifyChord, thinSubdivision]
