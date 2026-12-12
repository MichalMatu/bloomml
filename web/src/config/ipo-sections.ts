export const IPO_SECTION_LABELS = {
  devices: "Devices",
  signals: "Signals",
  outputs: "Outputs",
  processes: "Processes",
  targets: "Targets",
  validation: "Profile",
} as const

export type IpoSection = keyof typeof IPO_SECTION_LABELS

export function isIpoSection(value: string): value is IpoSection {
  return Object.prototype.hasOwnProperty.call(IPO_SECTION_LABELS, value)
}

export const IPO_GROUP_LABELS = {
  input: "Input",
  processing: "Processing",
  output: "Output",
} as const

export type IpoGroup = keyof typeof IPO_GROUP_LABELS

export function isIpoGroup(value: string): value is IpoGroup {
  return Object.prototype.hasOwnProperty.call(IPO_GROUP_LABELS, value)
}
