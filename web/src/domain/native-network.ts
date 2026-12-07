import { withNativeRequestTimeout } from "./native-request-timeout"

export type WifiMode = "ap" | "sta" | "ap_sta"
export type NetworkOperation = "idle" | "pending" | "saved" | "failed"
export type ScanState = "idle" | "pending" | "ready" | "failed"

export interface NetworkStatus {
  configured_mode: WifiMode
  active_mode: WifiMode
  sta_ip: string | null
  ap_ip: string | null
  configuration_available: boolean
  setup_access: boolean
  ap_protected: boolean
  // null means older firmware does not expose this capability.
  internet_time_enabled: boolean | null
  operation: NetworkOperation
}

export interface ScanNetwork {
  ssid_hex: string
  ssid: string
  rssi: number
  supported: boolean
}

export interface NetworkScan {
  state: ScanState
  networks: ScanNetwork[]
}

export const wifiModeLabels: Record<WifiMode, string> = {
  ap: "AP",
  sta: "STA",
  ap_sta: "AP + STA",
}

export function isWifiMode(value: unknown): value is WifiMode {
  return value === "ap" || value === "sta" || value === "ap_sta"
}

function isIp(value: unknown): value is string | null {
  return (
    value === null ||
    (typeof value === "string" &&
      value.split(".").length === 4 &&
      value
        .split(".")
        .every(
          (part) => /^(0|[1-9][0-9]{0,2})$/.test(part) && Number(part) <= 255
        ) &&
      value !== "0.0.0.0")
  )
}

export function decodeNetworkStatus(value: unknown): NetworkStatus {
  if (!value || typeof value !== "object")
    throw new Error("Invalid network status")
  const data = value as Record<string, unknown>
  if (
    data.schema_version !== 1 ||
    !isWifiMode(data.configured_mode) ||
    !isWifiMode(data.active_mode) ||
    !isIp(data.sta_ip) ||
    !isIp(data.ap_ip) ||
    typeof data.configuration_available !== "boolean" ||
    typeof data.setup_access !== "boolean" ||
    typeof data.ap_protected !== "boolean" ||
    (data.internet_time_enabled !== undefined &&
      typeof data.internet_time_enabled !== "boolean") ||
    !(
      data.operation === "idle" ||
      data.operation === "pending" ||
      data.operation === "saved" ||
      data.operation === "failed"
    )
  )
    throw new Error("Invalid network status")
  if (
    (data.active_mode === "ap" && data.sta_ip !== null) ||
    (data.active_mode === "sta" && data.ap_ip !== null) ||
    (data.configuration_available && !data.setup_access) ||
    (data.setup_access && data.ap_ip === null)
  )
    throw new Error("Inconsistent network status")
  return {
    configured_mode: data.configured_mode,
    active_mode: data.active_mode,
    sta_ip: data.sta_ip,
    ap_ip: data.ap_ip,
    configuration_available: data.configuration_available,
    setup_access: data.setup_access,
    ap_protected: data.ap_protected,
    internet_time_enabled: typeof data.internet_time_enabled === "boolean"
      ? data.internet_time_enabled : null,
    operation: data.operation,
  }
}

function validSsidHex(value: unknown): value is string {
  return (
    typeof value === "string" &&
    /^(?:[0-9a-f]{2}){1,32}$/.test(value) &&
    !value.match(/../g)?.includes("00")
  )
}

export function decodeNetworkScan(value: unknown): NetworkScan {
  if (!value || typeof value !== "object") throw new Error("Invalid scan")
  const data = value as Record<string, unknown>
  if (
    !(
      data.state === "idle" ||
      data.state === "pending" ||
      data.state === "ready" ||
      data.state === "failed"
    ) ||
    !Array.isArray(data.networks) ||
    data.networks.length > 12 ||
    (data.state !== "ready" && data.networks.length !== 0)
  )
    throw new Error("Invalid scan")
  const networks: ScanNetwork[] = []
  for (const item of data.networks) {
    if (
      !item ||
      !validSsidHex(item.ssid_hex) ||
      typeof item.supported !== "boolean" ||
      !Number.isInteger(item.rssi) ||
      item.rssi < -127 ||
      item.rssi > 0
    )
      throw new Error("Invalid scan entry")
    if (networks.some((network) => network.ssid_hex === item.ssid_hex)) continue
    const bytes = Uint8Array.from(
      item.ssid_hex.match(/../g) as string[],
      (part) => parseInt(part, 16)
    )
    networks.push({
      ssid_hex: item.ssid_hex,
      ssid: new TextDecoder().decode(bytes),
      supported: item.supported,
      rssi: item.rssi,
    })
  }
  return { state: data.state, networks }
}

function hex(text: string): string {
  return Array.from(new TextEncoder().encode(text), (byte) =>
    byte.toString(16).padStart(2, "0")
  ).join("")
}

export function encodeWifiRequest(
  mode: WifiMode,
  ssid: string,
  password: string,
  scannedHex?: string
): string {
  if (mode === "ap") return mode
  const name = scannedHex ?? hex(ssid)
  if (!validSsidHex(name) || !/^[ -~]{8,63}$/.test(password))
    throw new Error(
      "SSID must contain 1–32 bytes and password 8–63 printable ASCII characters."
    )
  return mode + " " + name + " " + hex(password)
}

async function getJson(path: string, signal: AbortSignal): Promise<unknown> {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch(path, {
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
        throw new Error("Controller unavailable")
      return await response.json()
    },
    signal
  )
}

export async function readNetworkStatus(
  signal: AbortSignal
): Promise<NetworkStatus> {
  return decodeNetworkStatus(await getJson("/api/v1/network", signal))
}

export async function readNetworkScan(
  signal: AbortSignal
): Promise<NetworkScan> {
  return decodeNetworkScan(await getJson("/api/v1/network/scan", signal))
}

async function submit(path: string, body?: string): Promise<void> {
  await withNativeRequestTimeout(5000, async (signal) => {
    const response = await fetch(path, {
      method: "POST",
      cache: "no-store",
      credentials: "omit",
      redirect: "error",
      signal,
      ...(body === undefined
        ? {}
        : { body, headers: { "Content-Type": "application/octet-stream" } }),
    })
    if (response.status !== 202) throw new Error("Setup unavailable or busy")
  })
}

export function requestNetworkScan(): Promise<void> {
  return submit("/api/v1/network/scan")
}

export function encodeApPassword(password: string): string {
  if (password === "") return "ap_password"
  if (!/^[ -~]{8,63}$/.test(password))
    throw new Error("Use 8–63 printable ASCII characters.")
  return "ap_password " + password
}

export function encodeInternetTime(enabled: boolean): string {
  if (typeof enabled !== "boolean") throw new Error("Invalid internet time setting")
  return enabled ? "internet_time on" : "internet_time off"
}

export function saveInternetTime(enabled: boolean): Promise<void> {
  return submit("/api/v1/network/config", encodeInternetTime(enabled))
}

export function saveApPassword(password: string): Promise<void> {
  return submit("/api/v1/network/config", encodeApPassword(password))
}

export function saveNetworkConfiguration(
  mode: WifiMode,
  ssid: string,
  password: string,
  scannedHex?: string
): Promise<void> {
  return submit(
    "/api/v1/network/config",
    encodeWifiRequest(mode, ssid, password, scannedHex)
  )
}
