import { DRIVER_CATALOG, PROCESS_CATALOG, SIGNAL_ROLES } from "./ipo-catalog"
import type { OutputRole } from "./ipo-catalog"
import type { IpoProfileV2 } from "./ipo-profile-model"

export function assessIpoProfile(profile: IpoProfileV2): string[] {
  const warnings: string[] = []
  const devices = new Map(profile.devices.map((d) => [d.id, d]))
  for (const device of profile.devices) {
    if (device.enabled && DRIVER_CATALOG[device.driver].status === "proposed") {
      warnings.push(
        device.label + ": planned driver; firmware adapter not implemented."
      )
    }
    if (device.locator.startsWith("runtime:")) {
      warnings.push(
        device.label +
          ": address is a build alias, not a physical device identity."
      )
    }
  }
  for (const signal of profile.signals) {
    if (!signal.sources.some((s) => devices.get(s.device_id)?.enabled)) {
      warnings.push(
        SIGNAL_ROLES[signal.role].label + ": no active measurement source."
      )
    }
    if (
      signal.sources.some(
        (s) =>
          devices.get(s.device_id)?.driver === "i2c.scd41" &&
          (s.channel === "temperature_c" || s.channel === "humidity_pct")
      )
    ) {
      warnings.push(
        "SCD41 T/RH is available in the input layer; alternate bindings remain unqualified drafts."
      )
    }
  }
  for (const proc of profile.processes) {
    if (!proc.enabled) continue
    const def = PROCESS_CATALOG[proc.kind]
    if (def.status === "proposed")
      warnings.push(
        def.label + ": planned process; runtime implementation unavailable."
      )
    for (const role of def.required) {
      const binding = profile.signals.find((s) => s.role === role)
      if (!binding?.sources.some((s) => devices.get(s.device_id)?.enabled)) {
        warnings.push(def.label + ": missing input " + SIGNAL_ROLES[role].label)
      }
    }
  }
  const currentFirmwareRoles: Partial<Record<OutputRole, string>> = {
    exhaust_fan: "socket:1",
    light: "socket:2",
    humidifier: "socket:3",
  }
  for (const output of profile.actuators) {
    const device = devices.get(output.device_id)
    const requiredLocator = currentFirmwareRoles[output.role]
    if (
      !requiredLocator ||
      device?.driver !== "rf433.binary_socket" ||
      device.locator !== requiredLocator ||
      output.channel !== "switch"
    ) {
      warnings.push(
        output.id +
          ": valid v2 definition but not mapped in current Mint firmware."
      )
    }
    if (
      (output.role === "exhaust_fan" &&
        (output.min_on_ms < 120000 || output.min_off_ms < 120000)) ||
      (output.role === "humidifier" &&
        (output.min_on_ms < 180000 || output.min_off_ms < 180000))
    ) {
      warnings.push(
        output.id + ": draft minimum ON/OFF times are below firmware policy."
      )
    }
    if (!devices.get(output.device_id)?.enabled) {
      warnings.push(output.id + ": associated physical output is disabled.")
    }
  }
  if (profile.links.length === 0) warnings.push("No process-to-output links.")
  warnings.push(
    "V2 is a draft: firmware retains Mint and fixed RF433 roles. NVS and v2 readback are diagnostic; profile activation is locked."
  )
  return [...new Set(warnings)]
}
