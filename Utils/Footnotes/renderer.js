import { Vector3 } from "three-core"

// DancerScene builds and poses the original model. Capture its scene graph at
// the renderer boundary so StepMania can draw it with the active video driver.
export let scene
export class MeshRenderer {
  domElement = {}
  setPixelRatio() {}
  setDrawingBufferSize() {}
  render(posedScene) { scene = posedScene }
}
export class SVGRenderer {}
export class OrbitControls {
  target = new Vector3()
  update() {}
  saveState() {}
  addEventListener() {}
}

export const Options = { practice: { stageCamera: [] } }
const colors = [0, 0x0390fc, 0x81b5de, 0xfcad03, 0xf0d190]
export function getParityColor(part) {
  return { toNumber: () => colors[part] }
}
