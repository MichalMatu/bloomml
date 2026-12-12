const idRegex = /^[a-z][a-z0-9_-]{1,39}$/

export function record(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value)
}
export function keys(
  value: unknown,
  path: string,
  fields: readonly string[],
  errors: string[]
): Record<string, unknown> | null {
  if (!record(value)) {
    errors.push(path + ": object required")
    return null
  }
  for (const name of fields) {
    if (!Object.prototype.hasOwnProperty.call(value, name))
      errors.push(path + ": missing " + name)
  }
  for (const name of Object.keys(value)) {
    if (!fields.includes(name)) errors.push(path + ": unknown field " + name)
  }
  return value
}
export function list(
  value: unknown,
  path: string,
  max: number,
  errors: string[]
): unknown[] {
  if (!Array.isArray(value) || value.length > max) {
    errors.push(path + ": expected a list with at most " + max + " items")
    return []
  }
  return value
}
export function identifier(
  value: unknown,
  path: string,
  errors: string[]
): void {
  if (typeof value !== "string" || !idRegex.test(value)) {
    errors.push(
      path + ": ID must contain 2–40 lowercase letters, digits, _ or -"
    )
  }
}
export function numberRange(
  value: unknown,
  path: string,
  min: number,
  max: number,
  errors: string[],
  integer = false
): void {
  if (
    typeof value !== "number" ||
    !Number.isFinite(value) ||
    value < min ||
    value > max ||
    (integer && !Number.isInteger(value))
  ) {
    errors.push(
      path + ": number " + min + "–" + max + (integer ? " (integer)" : "")
    )
  }
}
export function unique(
  value: unknown,
  seen: Set<string>,
  path: string,
  errors: string[]
): void {
  if (typeof value !== "string") return
  if (seen.has(value)) errors.push(path + ": duplicate " + value)
  seen.add(value)
}
