import { DancerScene } from "footnotes/gui/dancer/DancerScene"
import { DancerMotion } from "footnotes/gui/dancer/DancerMotion"
import { planMovement } from "./movementPlanner"
export { planMovement, checkMovement } from "./movementPlanner"
export { defaultPadRules, scorePadEdit, mayRemoveMine } from "./padRules"
export { convertPad } from "./padConverter"
export { checkPadChart } from "./padVerification"
export { defaultPadLimits } from "./padDensity"
import { Color } from "three-core"
import { scene } from "native-renderer"
import { nativeMount } from "./mount"

const displayColor = new Color()
let motion, dancer, meshes, transforms

// StepMania supplies its own timing conversions, including split chart timing.
export function prepare(input, secondsFromBeat, beatFromSeconds) {
  const { rate, end } = input
  const { chart, layout, parity } = planMovement(input, secondsFromBeat, beatFromSeconds)
  if (!parity || parity.states.length <= 2)
    throw new Error("Footnotes could not find a two-foot sequence for this chart.")
  motion = new DancerMotion(chart, layout, rate, end)
  dancer = new DancerScene(nativeMount(), () => {})
  dancer.setLayout(layout)
  dancer.resize(320, 240)
  dancer.draw(motion.sample(0))
  meshes = []
  scene.traverse(object => { if (object.isMesh) meshes.push(object) })
  transforms = new Float32Array(meshes.length * 20)
  return motion.restTime
}

// Indexed geometry stays in the native renderer. Only the world transforms
// and material colors change while the audio is playing.
export function geometry() {
  return meshes.map(mesh => {
    const { position, normal, color } = mesh.geometry.attributes
    const vertices = new Float32Array(position.count * 9)
    for (let i = 0; i < position.count; i++) {
      let rgb = [1, 1, 1]
      if (color) rgb = displayColor.fromBufferAttribute(color, i).convertLinearToSRGB().toArray()
      vertices.set([position.getX(i), position.getY(i), position.getZ(i),
        normal.getX(i), normal.getY(i), normal.getZ(i), ...rgb], i * 9)
    }
    const indices = mesh.geometry.index
    const triangles = indices ? Uint32Array.from(indices.array) : Uint32Array.from({length: position.count}, (_, i) => i)
    return [vertices.buffer, triangles.buffer]
  })
}

export function sample(second) {
  const pose = motion.sample(second)
  dancer.draw(pose)
  scene.updateMatrixWorld(true)
  meshes.forEach((mesh, i) => {
    const offset = i * 20
    transforms.set(mesh.matrixWorld.elements, offset)
    displayColor.copy(mesh.material.color).convertLinearToSRGB().toArray(transforms, offset + 16)
    transforms[offset + 19] = mesh.material.opacity
  })
  return [transforms.buffer, pose.coaching, pose.paceWarning]
}
