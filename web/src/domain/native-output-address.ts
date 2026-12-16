import { RF_PRESETS } from "./native-rf-presets"

// Mirror the qualified firmware transport capacity, not a required inventory size.
export const SHELLY_CHANNEL_CAPACITY = 6

export type RfAddress = {
  on: string
  off: string
  protocol: string
  bits: string
  pulseUs: string
  repeat: string
}

export const emptyRfAddress: RfAddress = {
  on: "",
  off: "",
  protocol: "2",
  bits: "32",
  pulseUs: "560",
  repeat: "10",
}

const integer = (s: string, low: number, high: number) =>
  /^(0|[1-9][0-9]*)$/.test(s) &&
  Number.isSafeInteger(Number(s)) &&
  Number(s) >= low &&
  Number(s) <= high

// Wire-level constraints mirror the existing bounded codec. Firmware remains
// responsible for frame encoding, airtime admission and physical validation.
export function encodeRfAddress(r: RfAddress): string {
  if (
    !integer(r.bits, 1, 32) ||
    !integer(r.protocol, 1, 12) ||
    !integer(r.pulseUs, 40, 2000) ||
    !integer(r.repeat, 1, 50)
  )
    return ""
  const max = 2 ** Number(r.bits) - 1
  if (!integer(r.on, 1, max) || !integer(r.off, 1, max) || r.on === r.off)
    return ""
  return ["rf433", r.on, r.off, r.protocol, r.bits, r.pulseUs, r.repeat].join(
    ":"
  )
}

// Same driver-scoped fingerprint as IpoRf433Locator.h. Never substitutes
// for the full configuration or generation-fenced owner context.
export function rf433Locator(frame: RfAddress): number {
  let hash = 2166136261
  for (const value of [
    frame.on,
    frame.off,
    frame.protocol,
    frame.bits,
    frame.pulseUs,
    frame.repeat,
  ]) {
    const n = Number(value)
    for (let i = 0; i < 4; i++)
      hash = Math.imul(hash ^ ((n >>> (8 * i)) & 255), 16777619) >>> 0
  }
  return (hash | 0x80000000) >>> 0
}

export function parseRfAddress(locator: string): RfAddress | undefined {
  const [prefix, on, off, protocol, bits, pulseUs, repeat, ...extra] =
    locator.split(":")
  if (prefix !== "rf433" || extra.length || repeat === undefined) return
  const r = { on, off, protocol, bits, pulseUs, repeat }
  return encodeRfAddress(r) === locator ? r : undefined
}

export function encodeShellyAddress(ip: string, channel: string): string {
  const match = /^(?:https?:\/\/)?([0-9.]+)\/?$/i.exec(ip.trim())
  if (!match) return ""
  ip = match[1]
  const parts = ip.split(".")
  if (
    parts.length !== 4 ||
    !parts.every((p) => integer(p, 0, 255)) ||
    !integer(channel, 0, 3)
  )
    return ""
  const [a, b, , d] = parts.map(Number)
  if (
    !(
      a === 10 ||
      (a === 172 && b >= 16 && b <= 31) ||
      (a === 192 && b === 168)
    ) ||
    d === 0 ||
    d === 255
  )
    return ""
  return "shelly:" + ip + ":" + channel
}

export function parseShellyAddress(locator: string) {
  const [prefix, ip, channel, ...extra] = locator.split(":")
  if (prefix !== "shelly" || extra.length || channel === undefined) return
  return encodeShellyAddress(ip, channel) === locator
    ? { ip, channel }
    : undefined
}

// A command collision is unsafe even when two presets use different pulse or
// repeat settings or swap ON and OFF. Compare both frame keys.
export function rfFrameKeys(locator: string): string[] {
  const preset = RF_PRESETS.find((p) => p.locator === locator)
  const custom = parseRfAddress(locator)
  const r = preset ?? custom
  if (!r) return []
  return [r.on, r.off].map((code) => [r.protocol, r.bits, code].join(":"))
}

export function rfAddressesOverlap(a: string, b: string): boolean {
  const keys = rfFrameKeys(a)
  return rfFrameKeys(b).some((key) => keys.includes(key))
}
