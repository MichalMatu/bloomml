import type { StatusSection } from "./native-status-view"

export function dashboardSummary(
  sections: readonly StatusSection[],
  connected: boolean
) {
  const read = (section: string, label: string) =>
    connected
      ? (sections
          .find((s) => s.title === section)
          ?.rows.find((r) => r.label === label)?.value ?? "Unavailable")
      : "Unavailable"
  return {
    temperature: read("Sensors", "Temperature"),
    humidity: read("Sensors", "Humidity"),
    vpd: read("Sensors", "Air VPD"),
    co2: read("Sensors", "CO₂"),
    activeTemperature: read("Processing", "Active temperature goal"),
    activeProfile: read("Controller", "Active profile"),
    temperatureReason: read("Processing", "Temperature · Rule"),
    clock: read("Controller", "RTC clock"),
    mode: read("Processing", "Mode"),
    decision: read("Processing", "Decision"),
    safety: read("Processing", "Safety status"),
    shadow: read("Processing", "ML Shadow"),
  }
}
export function liveOutputSections(
  status: readonly StatusSection[],
  meters: readonly StatusSection[],
  connected: boolean
) {
  // Keep transport observations separate from draft devices. Never identify an
  // endpoint by an editable device label or locator, or infer relay state from
  // a requested/resolved command.
  const mask = (s: StatusSection): StatusSection =>
    connected
      ? s
      : { ...s, rows: s.rows.map((r) => ({ ...r, value: "Unavailable" })) }
  return [
    ...status.filter((s) => s.kind === "output").map(mask),
    ...meters.map(mask),
  ]
}

const comparisonOutputs = [
  "Heating",
  "Cooling",
  "Exhaust",
  "Humidification",
  "Dehumidification",
  "CO₂ dosing",
] as const

export function engineComparisonRows(sections: readonly StatusSection[]) {
  const processing = sections.find((s) => s.title === "Processing")
  const display = (value: string | undefined) =>
    value && /^\d{1,3}%$/.test(value) && Number.parseInt(value, 10) <= 100
      ? value
      : "—"
  return comparisonOutputs.map((label) => {
    const row = processing?.rows.find(
      (r) => r.detail && r.label === label + " (Rule / Shadow)"
    )
    const [rule, shadow] = (row?.value ?? "").split(" / ")
    return { label, ml: display(shadow), rule: display(rule) }
  })
}

export function engineOutputStatus(value: string) {
  return value === "boot_locked · actuator_fault_latched"
    ? "Outputs locked · actuator fault"
    : value === "boot_locked · ok"
      ? "Outputs locked"
      : value
}
