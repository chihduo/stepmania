export function nativeMount() {
  return { getContext: () => ({}), addEventListener() {}, removeEventListener() {} }
}
