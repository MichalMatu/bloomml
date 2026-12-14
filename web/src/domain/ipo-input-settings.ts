import { DRIVER_CATALOG, SIGNAL_ROLES, SIGNAL_ROLE_IDS } from "./ipo-catalog"
import type { SignalRole } from "./ipo-catalog"
import { MAX_IPO_SIGNALS, MAX_IPO_SOURCES } from "./ipo-profile-model"
import type { IpoProfileV2 } from "./ipo-profile"

export type InputChannelAssignment = {
  channel: string
  role: SignalRole | null
  priority: number
}
export type InputSettings = {
  label: string
  enabled: boolean
  assignments: readonly InputChannelAssignment[]
}
export type InputSettingsResult =
  | { ok: true; profile: IpoProfileV2 }
  | {
      ok: false
      reason:
        | "missing_device"
        | "invalid_name"
        | "invalid_channel"
        | "invalid_role"
        | "invalid_priority"
        | "capacity"
    }

const roleChannels: Record<SignalRole, string> = {
  "inside.temperature_c": "temperature_c",
  "outside.temperature_c": "temperature_c",
  "inside.humidity_pct": "humidity_pct",
  "outside.humidity_pct": "humidity_pct",
  "inside.co2_ppm": "co2_ppm",
  "clock.time": "unix_time",
  "light.illuminance_lux": "illuminance_lux",
  "substrate.moisture_pct": "moisture_pct",
  "electrical.active_power_w": "active_power_w",
  "electrical.energy_wh": "energy_wh",
}

// Inventory is derived from the same catalog as channel editing. A valid
// imported input must remain editable even without a native live decoder.
export function draftInputDevices(profile: IpoProfileV2) {
  return profile.devices.filter((device) =>
    DRIVER_CATALOG[device.driver].channels.some(
      (channel) => channel.direction === "input"
    )
  )
}

export function describeInputChannels(profile: IpoProfileV2, id: string) {
  const device = profile.devices.find((d) => d.id === id)
  if (!device) return []
  return DRIVER_CATALOG[device.driver].channels
    .filter((c) => c.direction === "input")
    .map((channel) => ({
      channel: channel.id,
      compatibleRoles: SIGNAL_ROLE_IDS.filter(
        (role) =>
          SIGNAL_ROLES[role].unit === channel.unit &&
          roleChannels[role] === channel.id
      ),
      bindings: profile.signals.flatMap((signal) =>
        signal.sources.flatMap((source, priority) =>
          source.device_id === id && source.channel === channel.id
            ? [{ role: signal.role, priority }]
            : []
        )
      ),
    }))
}

// A single immutable graph transaction. Unedited channels, disabled-device
// bindings and unrelated processes/output links stay intact. Capacity failure
// never evicts a different sensor, partially updates the draft, or changes RAM.
export function applyInputSettings(
  profile: IpoProfileV2,
  id: string,
  settings: InputSettings
): InputSettingsResult {
  const device = profile.devices.find((d) => d.id === id)
  if (!device) return { ok: false, reason: "missing_device" }
  const label = settings.label.trim()
  if (!label || new TextEncoder().encode(label).length > 80)
    return { ok: false, reason: "invalid_name" }
  const channels = describeInputChannels(profile, id)
  const seen = new Set<string>()
  for (const assignment of settings.assignments) {
    const channel = channels.find((c) => c.channel === assignment.channel)
    if (!channel || seen.has(assignment.channel))
      return { ok: false, reason: "invalid_channel" }
    seen.add(assignment.channel)
    if (
      assignment.role !== null &&
      !channel.compatibleRoles.includes(assignment.role)
    )
      return { ok: false, reason: "invalid_role" }
    if (
      !Number.isInteger(assignment.priority) ||
      assignment.priority < 0 ||
      assignment.priority >= MAX_IPO_SOURCES
    )
      return { ok: false, reason: "invalid_priority" }
  }
  const signals = profile.signals.map((signal) => ({
    ...signal,
    sources: signal.sources.filter(
      (source) => source.device_id !== id || !seen.has(source.channel)
    ),
  }))
  for (const assignment of settings.assignments) {
    if (assignment.role === null) continue
    let binding = signals.find((s) => s.role === assignment.role)
    if (!binding) {
      if (signals.length >= MAX_IPO_SIGNALS) return { ok: false, reason: "capacity" }
      binding = { role: assignment.role, sources: [] }
      signals.push(binding)
    }
    if (binding.sources.length >= MAX_IPO_SOURCES) return { ok: false, reason: "capacity" }
    binding.sources.splice(
      Math.min(assignment.priority, binding.sources.length),
      0,
      { device_id: id, channel: assignment.channel }
    )
  }
  return {
    ok: true,
    profile: {
      ...profile,
      devices: profile.devices.map((d) =>
        d.id === id ? { ...d, label, enabled: settings.enabled } : d
      ),
      signals,
    },
  }
}
