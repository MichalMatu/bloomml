import {
  DRIVER_CATALOG,
  DRIVER_IDS,
  EFFECT_ROLE,
  PROCESS_CATALOG,
  SIGNAL_ROLE_IDS,
} from "./ipo-catalog"
import type { DriverId, OutputRole } from "./ipo-catalog"
import type { IpoProfileV2, Targets } from "./ipo-profile"
import { validateIpoProfile } from "./ipo-profile"
import { emptyNativeInputDraft } from "./native-ble-sensors"
import { createDefaultIpoProfile } from "./ipo-profile-model"
import { encodeRfAddress, rf433Locator } from "./native-output-address"

export type SavedConfiguration = { profile: IpoProfileV2; generation: number }

// The device emits this header on every successful GET, including an empty
// record. Do not infer generation zero from an absent or malformed header.
export function decodeConfirmedSavedConfiguration(
  buffer: ArrayBuffer,
  generationHeader: string | null
): SavedConfiguration {
  if (
    generationHeader === null ||
    !/^(0|[1-9][0-9]{0,9})$/.test(generationHeader)
  )
    return invalid()
  const generation = Number(generationHeader)
  if (generation > 0xffffffff) return invalid()
  const saved = decodeSavedConfiguration(buffer)
  if (generation !== saved.generation) return invalid()
  return saved
}

const channels = [
  "temperature_c",
  "humidity_pct",
  "co2_ppm",
  "unix_time",
  "illuminance_lux",
  "moisture_pct",
  "switch",
  "duty",
  "active_power_w",
  "energy_wh",
] as const
const roles: readonly OutputRole[] = [
  "exhaust_fan",
  "humidifier",
  "light",
  "heater",
  "cooler",
  "dehumidifier",
  "co2_doser",
]

function invalid(): never {
  throw new Error("Saved configuration is unreadable")
}

function locator(driver: DriverId, value: number) {
  switch (driver) {
    case "ble.tp357":
      return "runtime:tp357"
    case "ble.xiaomi":
      return "runtime:xiaomi"
    case "i2c.scd41":
    case "i2c.ds3231":
      return "i2c:0x" + value.toString(16)
    case "rf433.binary_socket":
      return "socket:" + value
    case "shelly.switch_meter":
    case "shelly.meter": {
      const network = value >>> 30
      const host = (value & 0x3fffffff) >>> 2
      const middle = (host >>> 16) & 255
      const low = [(host >>> 8) & 255, host & 255]
      const prefix =
        network === 1
          ? [10, middle]
          : network === 2
            ? [172, 16 + middle]
            : network === 3
              ? [192, 168]
              : invalid()
      return "shelly:" + prefix.concat(low).join(".") + ":" + (value & 3)
    }
    default:
      return invalid()
  }
}

// The response is the same verified neutral V3 record used by the NVS journal.
export function decodeSavedConfiguration(
  buffer: ArrayBuffer
): SavedConfiguration {
  const profile = emptyNativeInputDraft(createDefaultIpoProfile())
  if (!buffer.byteLength) return { profile, generation: 0 }
  if (buffer.byteLength < 70 || buffer.byteLength > 1536) return invalid()
  const view = new DataView(buffer)
  const end = buffer.byteLength - 4
  let crc = 0xffffffff
  for (let i = 0; i < end; i++) {
    crc ^= view.getUint8(i)
    for (let bit = 0; bit < 8; bit++)
      crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0)
  }
  if (~crc >>> 0 !== view.getUint32(end, true)) return invalid()
  let offset = 0
  function read(bytes: number, value: (at: number) => number) {
    if (offset + bytes > end) return invalid()
    const result = value(offset)
    offset += bytes
    return result
  }
  const u8 = () => read(1, (at) => view.getUint8(at))
  const u16 = () => read(2, (at) => view.getUint16(at, true))
  const u32 = () => read(4, (at) => view.getUint32(at, true))
  const f32 = () => read(4, (at) => view.getFloat32(at, true))
  const flag = () => {
    const value = u8()
    if (value > 1) return invalid()
    return value === 1
  }
  if (u32() !== 0x324f5049 || u16() !== 3) return invalid()
  const generation = u32()
  const deviceCount = u8(),
    signalCount = u8(),
    actuatorCount = u8()
  if (
    !generation ||
    deviceCount > 24 ||
    signalCount > 64 ||
    actuatorCount > 7 ||
    u8() !== 0 ||
    u8() !== 0 ||
    u16() !== 1
  )
    return invalid()

  const schedule = { day_start_hour: u8(), night_start_hour: u8() }
  const humidityMode = flag() ? "VPD" : "RH"
  const sensorTimeout = u32()
  if (u32() !== 0) return invalid()
  const targets = (): Targets => ({
    air_temperature_c: f32(),
    relative_humidity_pct: f32(),
    air_vpd_kpa: f32(),
  })
  const day = targets(),
    night = targets()
  for (const target of [day, night]) {
    target.co2_enabled = flag()
    target.co2_ppm = f32()
  }
  flag()
  flag()
  const temperatureEnabled = flag(),
    humidityEnabled = flag()
  profile.control = {
    humidity_mode: humidityMode,
    sensor_timeout_ms: sensorTimeout,
    schedule,
    targets: { day, night },
  }

  for (let i = 0; i < deviceCount; i++) {
    const id = "device_" + u16()
    const driver = DRIVER_IDS[u8()]
    if (!driver) return invalid()
    const physical = u32()
    const enabled = flag()
    let address = locator(driver, physical)
    if (driver === "rf433.binary_socket" && physical >= 0x80000000) {
      const frame = {
        on: String(u32()),
        off: String(u32()),
        protocol: String(u8()),
        bits: String(u8()),
        pulseUs: String(u16()),
        repeat: String(u8()),
      }
      address = encodeRfAddress(frame)
      if (!address || rf433Locator(frame) !== physical) return invalid()
    }
    profile.devices.push({
      id,
      driver,
      locator: address,
      enabled,
      label:
        driver === "rf433.binary_socket"
          ? address.startsWith("socket:")
            ? "RF433 " + address.replace("socket:", "Socket ")
            : "RF433 Custom"
          : driver === "shelly.switch_meter"
            ? "Shelly " + address.slice("shelly:".length)
            : DRIVER_CATALOG[driver].label,
    })
  }
  const priorities = new Map<string, number>()
  for (let i = 0; i < signalCount; i++) {
    const role = SIGNAL_ROLE_IDS[u8()]
    const device_id = "device_" + u16()
    const channel = channels[u8()]
    const priority = u8()
    if (!role || !channel || priority > 3) return invalid()
    const key = role + "|" + device_id + "|" + channel
    priorities.set(key, priority)
    const binding = profile.signals.find((signal) => signal.role === role)
    const source = { device_id, channel }
    if (binding) binding.sources.push(source)
    else profile.signals.push({ role, sources: [source] })
  }
  for (const signal of profile.signals) {
    const priority = (source: (typeof signal.sources)[number]) =>
      priorities.get(
        signal.role + "|" + source.device_id + "|" + source.channel
      ) ?? 4
    signal.sources.sort((a, b) => priority(a) - priority(b))
  }
  for (let i = 0; i < actuatorCount; i++) {
    const id = "output_" + u16(),
      device_id = "device_" + u16()
    const channel = channels[u8()],
      role = roles[u8()]
    if (!channel || !role || !flag()) return invalid()
    profile.actuators.push({
      id,
      device_id,
      channel,
      role,
      safe_state: "off",
      min_on_ms: u32(),
      min_off_ms: u32(),
    })
  }

  const roleConfigured = (role: OutputRole) =>
    profile.actuators.some((output) => output.role === role)
  profile.processes = [
    { id: "temperature", kind: "temperature", enabled: temperatureEnabled },
    { id: "humidity", kind: "humidity", enabled: humidityEnabled },
    { id: "co2_guard", kind: "co2_safety", enabled: true },
    { id: "light", kind: "light_schedule", enabled: roleConfigured("light") },
  ]
  if (roleConfigured("co2_doser"))
    profile.processes.push({
      id: "co2_target",
      kind: "co2_target",
      enabled: !!(day.co2_enabled || night.co2_enabled),
    })
  profile.links = profile.processes.flatMap((process) =>
    PROCESS_CATALOG[process.kind].effects.flatMap((effect) =>
      profile.actuators
        .filter((output) => output.role === EFFECT_ROLE[effect])
        .map((output) => ({
          process_id: process.id,
          actuator_id: output.id,
          effect,
        }))
    )
  )
  if (
    offset !== end ||
    validateIpoProfile(profile, { allowEmptyDevices: true }).length
  )
    return invalid()
  return { profile, generation }
}

export async function readSavedConfiguration(
  signal?: AbortSignal
): Promise<SavedConfiguration> {
  const timeout = AbortSignal.timeout(6000)
  const response = await fetch("/api/v1/configuration", {
    cache: "no-store",
    credentials: "omit",
    redirect: "error",
    signal: signal ? AbortSignal.any([signal, timeout]) : timeout,
  })
  if (
    !response.ok ||
    response.headers.get("content-type") !== "application/octet-stream"
  )
    throw new Error("Configuration unavailable")
  return decodeConfirmedSavedConfiguration(
    await response.arrayBuffer(),
    response.headers.get("X-BloomML-Configuration-Generation")
  )
}
