export const IPO_SECTION_LABELS = {
  devices: "Urządzenia",
  signals: "Sygnały",
  outputs: "Wyjścia",
  processes: "Procesy",
  targets: "Cele",
  validation: "Profil",
} as const

export type IpoSection = keyof typeof IPO_SECTION_LABELS

export function isIpoSection(value: string): value is IpoSection {
  return Object.prototype.hasOwnProperty.call(IPO_SECTION_LABELS, value)
}
