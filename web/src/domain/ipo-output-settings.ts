import {
  rfAddressesOverlap,
  SHELLY_CHANNEL_CAPACITY,
} from "./native-output-address"
import {
  DRIVER_CATALOG,
  DRIVER_IDS,
  EFFECT_ROLE,
  PROCESS_CATALOG,
  locatorMatches,
  validDriver,
  validOutputRole,
} from "./ipo-catalog"
import type { DriverId, OutputRole } from "./ipo-catalog"
import {
  MAX_IPO_DEVICES,
  MAX_IPO_ACTUATORS,
  MAX_IPO_LINKS,
  outputChannels,
} from "./ipo-profile"
import type { Actuator, Device, IpoProfileV2 } from "./ipo-profile"
import { disableOrphanLightSchedule, nextProfileId } from "./ipo-draft-graph"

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
        (d.locator.toLowerCase() === locator.toLowerCase() ||
          (settings.driver === "rf433.binary_socket" &&
            rfAddressesOverlap(d.locator, locator)))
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
      nextProfileId(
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
      nextProfileId(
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

// Native role-first draft transaction. Build links only for the new mapping
// (or a role change with no incompatible legacy links). Do not rewrite an
// imported graph merely because its label or minimum dwell was edited.
// The existing firmware admission, independent safety and physical owner
// remain unchanged; planned processes are not silently enabled.
export function saveNativeDraftOutput(
  profile: IpoProfileV2,
  id: string | null,
  settings: OutputSettings
): OutputSettingsResult {
  const prior =
    id === null ? undefined : profile.actuators.find((a) => a.device_id === id)
  if (
    settings.driver !== "rf433.binary_socket" &&
    settings.driver !== "shelly.switch_meter"
  )
    return { ok: false, reason: "invalid_device" }
  if (
    settings.driver === "rf433.binary_socket" &&
    !/^socket:[1-3]$/.test(settings.locator) &&
    !settings.locator.startsWith("rf433:")
  )
    return { ok: false, reason: "invalid_device" }
  // Role-first product flow owns these edges. Drop only the changed
  // actuator's old links; the shared validation and capacity checks still apply.
  const source =
    prior && prior.role !== settings.role
      ? {
          ...profile,
          links: profile.links.filter((link) => link.actuator_id !== prior.id),
        }
      : profile
  const result = saveDraftOutput(source, id, settings)
  if (!result.ok) return result
  const enabledShelly = (p: IpoProfileV2) =>
    p.devices.filter((d) => d.driver === "shelly.switch_meter" && d.enabled)
      .length
  const before = enabledShelly(profile)
  const after = enabledShelly(result.profile)
  // Do not silently drop newly configured channels from the bounded native
  // transport. Preserve imported oversized drafts and allow reducing them.
  if (after > SHELLY_CHANNEL_CAPACITY && after > before)
    return { ok: false, reason: "capacity" }
  if (prior?.role === settings.role)
    return { ok: true, profile: disableOrphanLightSchedule(result.profile) }
  const next = result.profile
  const device =
    id === null ? next.devices.at(-1) : next.devices.find((d) => d.id === id)
  const actuator = next.actuators.find((a) => a.device_id === device?.id)
  if (!actuator) return { ok: false, reason: "missing_device" }
  const added = next.processes.flatMap((process) => {
    const def = PROCESS_CATALOG[process.kind]
    if (def.status === "proposed") return []
    return def.effects
      .filter((effect) => EFFECT_ROLE[effect] === actuator.role)
      .filter(
        (effect) =>
          !next.links.some(
            (link) =>
              link.process_id === process.id &&
              link.actuator_id === actuator.id &&
              link.effect === effect
          )
      )
      .map((effect) => ({
        process_id: process.id,
        actuator_id: actuator.id,
        effect,
      }))
  })
  if (next.links.length + added.length > MAX_IPO_LINKS)
    return { ok: false, reason: "capacity" }
  return {
    ok: true,
    profile: disableOrphanLightSchedule({
      ...next,
      links: [...next.links, ...added],
      processes: next.processes.map((p) =>
        p.kind === "light_schedule" &&
        settings.role === "light" &&
        settings.enabled
          ? { ...p, enabled: true }
          : p
      ),
    }),
  }
}
