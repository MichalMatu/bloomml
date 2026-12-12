import {
  DRIVER_CATALOG,
  DRIVER_IDS,
  EFFECT_ROLE,
  locatorMatches,
  validDriver,
  validOutputRole,
} from "./ipo-catalog"
import type { DriverId, OutputRole } from "./ipo-catalog"
import {
  MAX_IPO_DEVICES,
  MAX_IPO_ACTUATORS,
  outputChannels,
} from "./ipo-profile"
import type { Actuator, Device, IpoProfileV2 } from "./ipo-profile"

export type OutputSettings = {
  driver: DriverId
  label: string
  locator: string
  enabled: boolean
  role: OutputRole
  minOn: number
  minOff: number
}
export type OutputSettingsResult =
  | { ok: true; profile: IpoProfileV2 }
  | {
      ok: false
      reason:
        | "missing_device"
        | "invalid_device"
        | "duplicate_device"
        | "capacity"
        | "invalid_times"
        | "linked_role"
        | "ambiguous_mapping"
    }

export const outputDrivers = DRIVER_IDS.filter(
  (id) => outputChannels(id).length > 0
)
export function draftOutputDevices(profile: IpoProfileV2) {
  return profile.devices.filter((d) => outputChannels(d.driver).length > 0)
}
export function outputMinSeconds(role: OutputRole) {
  return role === "exhaust_fan" ? 120 : role === "humidifier" ? 180 : 0
}
function freeId(prefix: string, ids: readonly string[]) {
  let n = 1
  while (ids.includes(prefix + n)) n++
  return prefix + n
}
// One physical device and its mapping are changed together. Neither operation
// contacts hardware or grants output authority. Preserve all unrelated graph edges.
export function saveDraftOutput(
  profile: IpoProfileV2,
  id: string | null,
  settings: OutputSettings
): OutputSettingsResult {
  const existing =
    id === null ? undefined : profile.devices.find((d) => d.id === id)
  if (id !== null && !existing) return { ok: false, reason: "missing_device" }
  const name = settings.label.trim()
  const locator = settings.locator.trim()
  if (
    !validDriver(settings.driver) ||
    !outputDrivers.includes(settings.driver) ||
    !validOutputRole(settings.role) ||
    !name ||
    new TextEncoder().encode(name).length > 80 ||
    !locatorMatches(settings.driver, locator) ||
    (existing && existing.driver !== settings.driver)
  )
    return { ok: false, reason: "invalid_device" }
  if (
    profile.devices.some(
      (d) =>
        d.id !== id &&
        DRIVER_CATALOG[d.driver].transport ===
          DRIVER_CATALOG[settings.driver].transport &&
        d.locator.toLowerCase() === locator.toLowerCase()
    )
  )
    return { ok: false, reason: "duplicate_device" }
  if (
    [settings.minOn, settings.minOff].some(
      (n) =>
        !Number.isFinite(n) || !Number.isInteger(n * 1000) || n < 0 || n > 3600
    )
  )
    return { ok: false, reason: "invalid_times" }
  const mapped =
    id === null ? [] : profile.actuators.filter((a) => a.device_id === id)
  if (mapped.length > 1) return { ok: false, reason: "ambiguous_mapping" }
  const current = mapped[0]
  if (
    current &&
    profile.links.some(
      (link) =>
        link.actuator_id === current.id &&
        EFFECT_ROLE[link.effect] !== settings.role
    )
  )
    return { ok: false, reason: "linked_role" }
  if (
    (!existing && profile.devices.length >= MAX_IPO_DEVICES) ||
    (!current && profile.actuators.length >= MAX_IPO_ACTUATORS)
  )
    return { ok: false, reason: "capacity" }
  const device: Device = {
    id:
      existing?.id ??
      freeId(
        "device_",
        profile.devices.map((d) => d.id)
      ),
    driver: settings.driver,
    label: name,
    locator,
    enabled: settings.enabled,
  }
  const actuator: Actuator = {
    id:
      current?.id ??
      freeId(
        "output_",
        profile.actuators.map((a) => a.id)
      ),
    device_id: device.id,
    channel: current?.channel ?? outputChannels(device.driver)[0],
    role: settings.role,
    safe_state: "off",
    min_on_ms: Math.round(settings.minOn * 1000),
    min_off_ms: Math.round(settings.minOff * 1000),
  }
  if (!outputChannels(device.driver).includes(actuator.channel))
    return { ok: false, reason: "invalid_device" }
  return {
    ok: true,
    profile: {
      ...profile,
      devices: existing
        ? profile.devices.map((d) => (d.id === id ? device : d))
        : [...profile.devices, device],
      actuators: current
        ? profile.actuators.map((a) => (a.id === current.id ? actuator : a))
        : [...profile.actuators, actuator],
    },
  }
}
