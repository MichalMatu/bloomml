import exampleV2 from "../../../profiles/crowpanel-ipo.v2.json"
import { DRIVER_CATALOG, DRIVER_IDS, SIGNAL_ROLES } from "./ipo-catalog"
import type {
  DriverId,
  Effect,
  OutputRole,
  ProcessKind,
  SignalRole,
} from "./ipo-catalog"

export type Device = {
  id: string
  label: string
  driver: DriverId
  locator: string
  enabled: boolean
}
export type SignalSource = { device_id: string; channel: string }
export type SignalBinding = { role: SignalRole; sources: SignalSource[] }
export type Actuator = {
  id: string
  device_id: string
  channel: string
  role: OutputRole
  safe_state: "off"
  min_on_ms: number
  min_off_ms: number
}
export type Process = { id: string; kind: ProcessKind; enabled: boolean }
export type ProcessLink = {
  process_id: string
  actuator_id: string
  effect: Effect
}
export type Targets = {
  air_temperature_c: number
  relative_humidity_pct: number
  air_vpd_kpa: number
  co2_enabled?: boolean
  co2_ppm?: number
}
export interface IpoProfileV2 {
  kind: "bloomml.device-profile"
  schema_version: 2
  deployment_status: "draft_not_applied"
  profile_id: string
  board: string
  devices: Device[]
  signals: SignalBinding[]
  actuators: Actuator[]
  processes: Process[]
  links: ProcessLink[]
  control: {
    humidity_mode: "RH" | "VPD"
    sensor_timeout_ms: number
    schedule: { day_start_hour: number; night_start_hour: number }
    targets: { day: Targets; night: Targets }
  }
}
export const MAX_IPO_DEVICES = 24
export const MAX_IPO_SIGNALS = 16
export const MAX_IPO_SOURCES = 4
export const MAX_IPO_ACTUATORS = 24
export const MAX_IPO_PROCESSES = 16
export const MAX_IPO_LINKS = 48
export function createDefaultIpoProfile(): IpoProfileV2 {
  const profile = structuredClone(exampleV2) as unknown as IpoProfileV2
  const labels: Record<string, string> = {
    tp357: "TP357",
    xiaomi: "Xiaomi",
    scd41: "SCD41",
    rtc: "DS3231 RTC",
    fan_socket: "Socket 1 · Exhaust",
    lamp_socket: "Socket 2 · Light",
    humidifier_socket: "Socket 3 · Humidifier",
  }
  for (const d of profile.devices) if (labels[d.id]) d.label = labels[d.id]
  return profile
}

export function createIpoDevice(id: string, driver: DriverId): Device {
  const definitions = DRIVER_CATALOG[driver]
  const preset: Record<DriverId, string> = {
    "ble.tp357": "runtime:tp357",
    "ble.xiaomi": "runtime:xiaomi",
    "i2c.scd41": "i2c:0x62",
    "i2c.ds3231": "i2c:0x68",
    "i2c.bme280": "i2c:0x76",
    "i2c.bh1750": "i2c:0x23",
    "adc.soil": "adc:0",
    "rf433.binary_socket": "socket:4",
    "gpio.relay": "gpio:4",
    "pwm.channel": "pwm:0",
    "modbus.relay": "modbus:1:1",
    "shelly.meter": "shelly:" + id,
    "shelly.switch_meter": "shelly:" + id,
  }
  return {
    id,
    label: definitions.label,
    driver,
    locator: preset[driver],
    enabled: true,
  }
}

export function outputChannels(driver: DriverId): string[] {
  return DRIVER_CATALOG[driver].channels
    .filter((c) => c.direction === "output")
    .map((c) => c.id)
}
export function inputChannels(driver: DriverId, role: SignalRole): string[] {
  return DRIVER_CATALOG[driver].channels
    .filter(
      (c) => c.direction === "input" && c.unit === SIGNAL_ROLES[role].unit
    )
    .map((c) => c.id)
}
export { DRIVER_IDS }
