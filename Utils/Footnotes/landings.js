// Upstream generates the playable graph, shoe contacts and landing costs.
// QuickJS passes only the numeric comparison of landing pairs to StepMania.
const packedChoices = new WeakMap()

function pack(choices) {
  let table = packedChoices.get(choices)
  if (table) return table
  const size = choices.length
  table = new Float64Array(size * size * 3)
  for (const [from, row] of choices.entries()) {
    for (const { index, fast, excess, comfort } of row) {
      const offset = (from * size + index) * 3
      table[offset] = fast + 1 // Zero marks an unavailable landing.
      table[offset + 1] = excess
      table[offset + 2] = comfort
    }
  }
  packedChoices.set(choices, table)
  return table
}

class Placements extends Array {
  constructor(size) {
    super()
    this.scores = new Float64Array(size * size * 6)
  }

  // The planner inspects individual scores only when choosing its final trail.
  *[Symbol.iterator]() {
    for (let pair = 0; pair < this.length; pair++) {
      if (!this[pair]) continue
      const [fast, swings, crossed, cost, excess, comfort] = this.scores.subarray(pair * 6, pair * 6 + 6)
      yield { ...this[pair], fast: fast - 1, swings, crossed, cost, excess, comfort }
    }
  }
}

function placements(group, size) {
  if (group.placements instanceof Placements) return group.placements
  const root = group.placements[0]
  const result = new Placements(size)
  if (root) {
    result[0] = root
    result.scores[0] = 1 // Reachable, with zero fast beats.
  }
  group.placements = result
  return result
}

let changes = new Uint32Array(0)
export function extendNativeLandings(group, destination, node, [left, right], swings, crossed, effort) {
  const size = left.choices.length
  const pairs = size * size
  if (changes.length !== 2 * pairs) changes = new Uint32Array(2 * pairs)
  const from = placements(group, size), to = placements(destination, size)
  const count = globalThis.footnotesRelaxLandings(from.scores.buffer, to.scores.buffer,
    pack(left.choices).buffer, pack(right.choices).buffer, changes.buffer,
    size, swings, crossed, effort, left.turnFast || right.turnFast)
  // Keep only winning predecessors. The next layer can then free these score
  // matrices while its backpointers retain the selected routes to the start.
  for (let i = 0; i < count; i++) {
    const pair = changes[i], prior = from[changes[pairs + pair]]
    if (to[pair]) to[pair].from = prior
    else to[pair] = { from: prior, node, pair }
  }
}
