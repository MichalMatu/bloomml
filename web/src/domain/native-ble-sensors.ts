import {
  MAX_IPO_DEVICES,
  MAX_IPO_SIGNALS,
  MAX_IPO_SOURCES,
} from "./ipo-profile-model"
import type { Device, IpoProfileV2 } from "./ipo-profile"
import type { SignalRole } from "./ipo-catalog"
import { withNativeRequestTimeout } from "./native-request-timeout"

export type BleKind = "tp357" | "tp357s" | "bthome_v2"
export type BleSensor = {
  mac: string
  kind: BleKind
  age: number | null
  temperature: number | null
  humidity: number | null
  battery: number | null
  rssi: number | null
}
const macPattern = /^(?:[0-9A-F]{2}:){5}[0-9A-F]{2}$/
export const bleDriver = (sensor: BleSensor) =>
  sensor.kind === "bthome_v2" ? ("ble.xiaomi" as const) : ("ble.tp357" as const)
export const sensorName = (sensor: BleSensor) =>
  ({ tp357: "TP357", tp357s: "TP357S", bthome_v2: "BTHome" })[sensor.kind] +
  "-" +
  sensor.mac.replaceAll(":", "").slice(-4)
export const sensorLocator = (sensor: BleSensor) => "ble:" + sensor.mac
export const RUNTIME_BLE_INPUTS = [
  { driver: "ble.tp357", locator: "runtime:tp357", label: "TP357 BLE" },
  { driver: "ble.xiaomi", locator: "runtime:xiaomi", label: "Xiaomi BLE" },
] as const
export type RuntimeBleInput = (typeof RUNTIME_BLE_INPUTS)[number]
export function isRuntimeBleInput(device: Device) {
  return RUNTIME_BLE_INPUTS.some(
    (d) => d.driver === device.driver && d.locator === device.locator
  )
}
export function availableRuntimeBleInputs(
  profile: IpoProfileV2,
  discovered: readonly BleSensor[]
) {
  return RUNTIME_BLE_INPUTS.filter(
    (d) =>
      !profile.devices.some((existing) => existing.driver === d.driver) &&
      discovered.some((sensor) => bleDriver(sensor) === d.driver)
  )
}
export function decodeBleSensors(value: unknown): BleSensor[] {
  if (!value || typeof value !== "object")
    throw new Error("Invalid discovery frame")
  const frame = value as Record<string, unknown>
  if (
    frame.schema_version !== 1 ||
    !Array.isArray(frame.devices) ||
    frame.devices.length > 12
  )
    throw new Error("Invalid discovery frame")
  const seen = new Set<string>()
  const finite = (n: unknown): n is number =>
    typeof n === "number" && Number.isFinite(n)
  const sensors: BleSensor[] = []
  for (const raw of frame.devices) {
    if (!raw || typeof raw !== "object") throw new Error("Invalid device")
    const d = raw as Record<string, unknown>
    if (
      typeof d.mac !== "string" ||
      !macPattern.test(d.mac) ||
      (d.kind !== "tp357" && d.kind !== "tp357s" && d.kind !== "bthome_v2")
    )
      throw new Error("Invalid device identity")
    if (seen.has(d.mac)) throw new Error("Ambiguous BLE identity")
    seen.add(d.mac)
    if (
      !finite(d.accepted) ||
      !Number.isSafeInteger(d.accepted) ||
      d.accepted < 0
    )
      throw new Error("Invalid observation")
    if (d.accepted === 0) continue
    if (
      !finite(d.last_valid_age_ms) ||
      d.last_valid_age_ms < 0 ||
      !finite(d.temperature_c) ||
      !finite(d.humidity_pct) ||
      d.humidity_pct < 0 ||
      d.humidity_pct > 100
    )
      throw new Error("Invalid measurement")
    sensors.push({
      mac: d.mac,
      kind: d.kind,
      age: d.last_valid_age_ms,
      temperature: d.temperature_c,
      humidity: d.humidity_pct,
      battery:
        finite(d.reported_battery_pct) &&
        Number.isInteger(d.reported_battery_pct) &&
        d.reported_battery_pct >= 0 &&
        d.reported_battery_pct <= 100
          ? d.reported_battery_pct
          : null,
      rssi:
        finite(d.rssi_dbm) && d.rssi_dbm >= -127 && d.rssi_dbm <= 0
          ? d.rssi_dbm
          : null,
    })
  }
  return sensors
}
export async function readBleSensors(signal: AbortSignal) {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/ble/discovery", {
        method: "GET",
        cache: "no-store",
        credentials: "omit",
        redirect: "error",
        signal: requestSignal,
        headers: { Accept: "application/json" },
      })
      if (
        !response.ok ||
        !response.headers.get("content-type")?.includes("application/json")
      )
        throw new Error("Discovery unavailable")
      return decodeBleSensors(await response.json())
    },
    signal
  )
}
export function observedSensor(device: Device, sensors: readonly BleSensor[]) {
  return sensors.find(
    (s) =>
      sensorLocator(s).toLowerCase() === device.locator.toLowerCase() &&
      bleDriver(s) === device.driver
  )
}

export type SensorRole = "inside" | "outside" | "none" | "custom"
const groups = {
  inside: ["inside.temperature_c", "inside.humidity_pct"],
  outside: ["outside.temperature_c", "outside.humidity_pct"],
} as const
const pairedRoles: readonly SignalRole[] = [...groups.inside, ...groups.outside]
export function sensorAssignment(
  profile: IpoProfileV2,
  id: string
): { role: SensorRole; priority: number } {
  const found = profile.signals.flatMap((s) =>
    s.sources.flatMap((source, index) =>
      source.device_id === id
        ? [{ role: s.role, index, channel: source.channel }]
        : []
    )
  )
  if (!found.length) return { role: "none", priority: 0 }
  for (const role of ["inside", "outside"] as const) {
    const [t, h] = groups[role]
    const first = found.find(
      (s) => s.role === t && s.channel === "temperature_c"
    )
    const second = found.find(
      (s) => s.role === h && s.channel === "humidity_pct"
    )
    if (found.length === 2 && first && second && first.index === second.index)
      return { role, priority: first.index }
  }
  return { role: "custom", priority: 0 }
}
// One draft graph; paired assignments update atomically, never evict a source.
export function assignSensor(
  profile: IpoProfileV2,
  id: string,
  role: Exclude<SensorRole, "custom">,
  priority: number
): IpoProfileV2 | null {
  const device = profile.devices.find((d) => d.id === id)
  if (
    !device ||
    (device.driver !== "ble.tp357" && device.driver !== "ble.xiaomi")
  )
    return null
  const next = profile.signals.map((s) =>
    pairedRoles.includes(s.role)
      ? { ...s, sources: s.sources.filter((x) => x.device_id !== id) }
      : s
  )
  if (role === "none") return { ...profile, signals: next }
  const target = groups[role]
  const sources = target.map(
    (r) => next.find((s) => s.role === r)?.sources ?? []
  )
  if (sources.some((s) => s.length >= MAX_IPO_SOURCES)) return null
  const position = Math.min(
    Math.max(0, priority),
    ...sources.map((s) => s.length)
  )
  for (const [index, r] of target.entries()) {
    const list = [...sources[index]]
    list.splice(position, 0, {
      device_id: id,
      channel: index === 0 ? "temperature_c" : "humidity_pct",
    })
    const existing = next.findIndex((s) => s.role === r)
    if (existing < 0) next.push({ role: r, sources: list })
    else next[existing] = { role: r, sources: list }
  }
  if (next.length > MAX_IPO_SIGNALS) return null
  return { ...profile, signals: next }
}

export const BOARD_INPUTS = [
  { id: "scd41", driver: "i2c.scd41", locator: "i2c:0x62", label: "SCD41" },
  { id: "rtc", driver: "i2c.ds3231", locator: "i2c:0x68", label: "DS3231 RTC" },
] as const
export type BoardInput = (typeof BOARD_INPUTS)[number]
export function isBoardInput(device: Device) {
  return BOARD_INPUTS.some(
    (d) =>
      d.driver === device.driver &&
      d.locator.toLowerCase() === device.locator.toLowerCase()
  )
}
export function isPhysicalBleInput(device: Device) {
  return (
    (device.driver === "ble.tp357" || device.driver === "ble.xiaomi") &&
    /^ble:(?:[0-9a-f]{2}:){5}[0-9a-f]{2}$/i.test(device.locator)
  )
}
export function emptyNativeInputDraft(profile: IpoProfileV2): IpoProfileV2 {
  // Fresh native browser draft: no example sensors or example outputs.
  // Keep the target and protected process definitions. This is not a migration
  // of saved drafts, a firmware profile, or an activation operation.
  return {
    ...profile,
    profile_id: "controller",
    devices: [],
    signals: profile.signals.map((s) => ({ ...s, sources: [] })),
    actuators: [],
    links: [],
    processes: profile.processes.map((p) =>
      p.kind === "light_schedule" ? { ...p, enabled: false } : p
    ),
  }
}
export function addBoardInput(
  profile: IpoProfileV2,
  input: BoardInput
): IpoProfileV2 {
  if (
    profile.devices.length >= MAX_IPO_DEVICES ||
    profile.devices.some(
      (d) => d.locator.toLowerCase() === input.locator.toLowerCase()
    )
  )
    return profile
  let id: string = input.id
  let n = 1
  while (profile.devices.some((d) => d.id === id)) id = input.id + "_" + n++
  return {
    ...profile,
    devices: [
      ...profile.devices,
      {
        id,
        driver: input.driver,
        locator: input.locator,
        label: input.label,
        enabled: true,
      },
    ],
  }
}
export function boardRole(device: Device): SignalRole {
  return device.driver === "i2c.scd41" ? "inside.co2_ppm" : "clock.time"
}
// Quick board controls represent only the ordinary single CO2 / clock
// assignment. Independent T/RH or multiple role mappings stay in the editor.
export function boardAssignment(
  profile: IpoProfileV2,
  id: string
): { role: "none" | "assigned" | "custom"; priority: number } {
  const device = profile.devices.find((d) => d.id === id)
  if (!device || !isBoardInput(device)) return { role: "none", priority: -1 }
  const role = boardRole(device)
  const channel = device.driver === "i2c.scd41" ? "co2_ppm" : "unix_time"
  const bindings = profile.signals.flatMap((s) =>
    s.sources.flatMap((source, index) =>
      source.device_id === id
        ? [{ role: s.role, channel: source.channel, index }]
        : []
    )
  )
  if (bindings.length === 0) return { role: "none", priority: -1 }
  if (
    bindings.length === 1 &&
    bindings[0].role === role &&
    bindings[0].channel === channel
  )
    return { role: "assigned", priority: bindings[0].index }
  return { role: "custom", priority: -1 }
}

export function assignBoardInput(
  profile: IpoProfileV2,
  id: string,
  enabled: boolean
): IpoProfileV2 {
  const d = profile.devices.find((d) => d.id === id)
  if (
    !d ||
    !d.enabled ||
    !isBoardInput(d) ||
    boardAssignment(profile, id).role === "custom"
  )
    return profile
  const role = boardRole(d)
  const channel = d.driver === "i2c.scd41" ? "co2_ppm" : "unix_time"
  const binding = profile.signals.find((s) => s.role === role)
  const sources = (binding?.sources ?? []).filter((s) => s.device_id !== id)
  if (enabled && sources.length >= MAX_IPO_SOURCES) return profile
  if (enabled) sources.unshift({ device_id: id, channel })
  if (!binding && profile.signals.length >= MAX_IPO_SIGNALS) return profile
  return {
    ...profile,
    signals: binding
      ? profile.signals.map((s) => (s.role === role ? { ...s, sources } : s))
      : [...profile.signals, { role, sources }],
  }
}
