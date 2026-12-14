import { hmac } from "@noble/hashes/hmac.js"
import { sha256 } from "@noble/hashes/sha2.js"
import { parseShellyAddress } from "./native-output-address"

export const profileOps = {
  status: 0,
  preview: 1,
  apply: 2,
  discard: 3,
  quiesce: 4,
  resume: 5,
  save: 6,
  restore: 7,
  observeShelly: 8,
  enrollShelly: 9,
} as const
export type ProfileOperation = keyof typeof profileOps
export type PreviewToken = { base_generation: number; candidate_crc32: number }
export type OwnerEndpoint = {
  endpoint: number
  role: number
  revision: string
  lifecycle_generation: string
  manual: boolean
  requested_on: boolean
  admitted: boolean
}
export type OwnerContext = {
  boot_id: string
  configuration_generation: string
  endpoints: OwnerEndpoint[]
}
export type OwnerAction = "auto" | "off" | "on"
export type ProfileReply = {
  owner?: OwnerContext
  status: number
  result: number
  failure: number
  operation_accepted: boolean
  runtime_quiesced: boolean
  preview: PreviewToken & {
    valid: boolean
    candidate_generation: number
    status: number
  }
  active: {
    generation: number
    neutral_ram: boolean
    fingerprint: number
    stored_generation: number
  }
}
const encoder = new TextEncoder()
const domain = encoder.encode("BLOOMML-OWNER-PROFILE-V1")
const u64max = (1n << 64n) - 1n
function positive64(raw: string): bigint {
  if (!/^\d{1,20}$/.test(raw)) throw new Error("Invalid owner proof")
  const n = BigInt(raw)
  if (n <= 0n || n > u64max) throw new Error("Invalid owner proof")
  return n
}
// This is an address scope, not a claim that HTTP authenticates the
// server. Use the device-served panel only on a trusted local network.
export function localOwnerOrigin(
  location: Pick<Location, "protocol" | "hostname">
) {
  if (location.protocol !== "http:") return false
  if (["127.0.0.1", "localhost", "[::1]"].includes(location.hostname))
    return true
  const parts = location.hostname.split(".")
  if (
    parts.length !== 4 ||
    parts.some((p) => !/^(0|[1-9]\d{0,2})$/.test(p) || Number(p) > 255)
  )
    return false
  const [a, b] = parts.map(Number)
  return (
    a === 10 || (a === 172 && b >= 16 && b <= 31) || (a === 192 && b === 168)
  )
}
export function ownerTag(key: Uint8Array, transcript: Uint8Array) {
  return hmac(sha256, key, transcript)
}
export function shellyIdentityRecord(
  locator: string,
  rawMac: string,
  generation: string
) {
  const address = parseShellyAddress(locator)
  const mac = rawMac.replace(/[:-]/g, "").toLowerCase()
  if (
    !address ||
    !/^[0-9a-f]{12}$/.test(mac) ||
    /^0{12}$|^f{12}$/.test(mac) ||
    parseInt(mac.slice(0, 2), 16) & 1 ||
    !["3", "4"].includes(generation) ||
    (generation === "3" && address.channel !== "0")
  )
    throw new Error("Invalid Shelly identity")
  const byte = (value: string) => Number(value).toString(16).padStart(2, "0")
  return (
    address.ip.split(".").map(byte).join("") +
    mac +
    byte(generation) +
    byte(address.channel)
  )
}
export function parseOwnerGrant(line: string) {
  const match =
    /^owner_proof service=(\d+) epoch=(\d+) now_ms=(\d+) expires_ms=(\d+) key=([a-fA-F0-9]{64})$/.exec(
      line.trim()
    )
  if (!match) throw new Error("Invalid owner proof")
  const service = positive64(match[1]),
    epoch = positive64(match[2])
  const now = positive64(match[3]),
    expires = positive64(match[4])
  if (expires <= now) throw new Error("Expired owner proof")
  const key = Uint8Array.from(match[5].match(/../g)!, (v) => parseInt(v, 16))
  return { service, epoch, expires, key }
}
export function profileTranscript(
  service: bigint,
  epoch: bigint,
  counter: bigint,
  deadline: bigint,
  operation: ProfileOperation,
  json = "",
  token?: PreviewToken
) {
  const body = encoder.encode(json)
  if (
    [service, epoch, counter, deadline].some((v) => v <= 0n || v > u64max) ||
    body.length > 32768 ||
    ["preview", "observeShelly", "enrollShelly"].includes(operation) !==
      Boolean(body.length) ||
    ((operation === "observeShelly" || operation === "enrollShelly") &&
      !/^[0-9a-f]{24}$/i.test(json)) ||
    (operation === "apply") !== Boolean(token)
  )
    throw new Error("Invalid profile request")
  const base = token?.base_generation ?? 0,
    crc = token?.candidate_crc32 ?? 0
  if (
    ![base, crc].every((v) => Number.isInteger(v) && v >= 0 && v <= 0xffffffff)
  )
    throw new Error("Invalid preview token")
  const result = new Uint8Array(domain.length + 41 + body.length)
  result.set(domain)
  const view = new DataView(result.buffer)
  let pos = domain.length
  for (const n of [service, epoch, counter, deadline]) {
    view.setBigUint64(pos, n)
    pos += 8
  }
  view.setUint32(pos, base)
  view.setUint32(pos + 4, crc)
  view.setUint8(pos + 8, profileOps[operation])
  result.set(body, pos + 9)
  return result
}
function unsigned32(value: unknown): value is number {
  return (
    typeof value === "number" &&
    Number.isInteger(value) &&
    value >= 0 &&
    value <= 0xffffffff
  )
}
export function decodeProfileReply(value: unknown): ProfileReply {
  if (!value || typeof value !== "object")
    throw new Error("Invalid controller response")
  const r = value as ProfileReply & { physical_confirmed?: boolean }
  if (
    !unsigned32(r.status) ||
    !unsigned32(r.result) ||
    !unsigned32(r.failure) ||
    typeof r.operation_accepted !== "boolean" ||
    typeof r.runtime_quiesced !== "boolean" ||
    !r.preview ||
    typeof r.preview.valid !== "boolean" ||
    ![
      r.preview.base_generation,
      r.preview.candidate_generation,
      r.preview.candidate_crc32,
      r.preview.status,
    ].every(unsigned32) ||
    !r.active ||
    typeof r.active.neutral_ram !== "boolean" ||
    ![
      r.active.generation,
      r.active.fingerprint,
      r.active.stored_generation,
    ].every(unsigned32) ||
    r.physical_confirmed !== false
  )
    throw new Error("Invalid controller response")
  return r
}
const outputDomain = encoder.encode("BLOOMML-OWNER-OUTPUT-V1")
function uint64Text(raw: unknown, allowZero = false): raw is string {
  return (
    typeof raw === "string" &&
    /^\d{1,20}$/.test(raw) &&
    BigInt(raw) <= u64max &&
    (allowZero || BigInt(raw) > 0n)
  )
}
export function decodeOwnerContext(raw: unknown): OwnerContext {
  if (!raw || typeof raw !== "object") throw new Error("Invalid owner context")
  const c = raw as OwnerContext
  if (
    !uint64Text(c.boot_id, true) ||
    !uint64Text(c.configuration_generation, true) ||
    !Array.isArray(c.endpoints) ||
    c.endpoints.length > 24
  )
    throw new Error("Invalid owner context")
  const seen = new Set<number>()
  for (const e of c.endpoints) {
    if (
      !e ||
      !unsigned32(e.endpoint) ||
      e.endpoint === 0 ||
      e.endpoint > 65535 ||
      seen.has(e.endpoint) ||
      !unsigned32(e.role) ||
      e.role > 6 ||
      !uint64Text(e.revision, true) ||
      !uint64Text(e.lifecycle_generation, true) ||
      typeof e.manual !== "boolean" ||
      typeof e.requested_on !== "boolean" ||
      typeof e.admitted !== "boolean" ||
      (e.admitted &&
        (!uint64Text(c.boot_id) ||
          !uint64Text(c.configuration_generation) ||
          !uint64Text(e.lifecycle_generation)))
    )
      throw new Error("Invalid owner endpoint")
    seen.add(e.endpoint)
  }
  return c
}
export function outputTranscript(
  service: bigint,
  epoch: bigint,
  counter: bigint,
  deadline: bigint,
  context: OwnerContext,
  endpoint: OwnerEndpoint,
  action: OwnerAction
) {
  const c = decodeOwnerContext(context)
  const e = c.endpoints.find((row) => row.endpoint === endpoint.endpoint)
  if (!e || e !== endpoint) throw new Error("Endpoint binding changed")
  const values = [
    service,
    epoch,
    counter,
    BigInt(c.boot_id),
    BigInt(c.configuration_generation),
    BigInt(e.lifecycle_generation),
    BigInt(e.revision),
    deadline,
  ]
  if (values.some((n, i) => n < 0n || n > u64max || (i !== 6 && n === 0n)))
    throw new Error("Invalid command fence")
  const wire = new Uint8Array(outputDomain.length + 68)
  wire.set(outputDomain)
  const view = new DataView(wire.buffer)
  let pos = outputDomain.length
  for (const n of values) {
    view.setBigUint64(pos, n)
    pos += 8
  }
  view.setUint16(pos, e.endpoint)
  view.setUint8(pos + 2, e.role)
  view.setUint8(pos + 3, ({ auto: 0, off: 1, on: 2 } as const)[action])
  return wire
}
export class NativeOwnerProfile {
  private counter = 0n
  private inFlight = false
  private readonly service: bigint
  private readonly epoch: bigint
  private readonly expires: bigint
  private readonly key: Uint8Array
  private constructor(
    service: bigint,
    epoch: bigint,
    expires: bigint,
    key: Uint8Array
  ) {
    this.service = service
    this.epoch = epoch
    this.expires = expires
    this.key = key
  }
  static connect(line: string) {
    if (!localOwnerOrigin(window.location))
      throw new Error("Local panel required")
    const grant = parseOwnerGrant(line)
    return new NativeOwnerProfile(
      grant.service,
      grant.epoch,
      grant.expires,
      grant.key
    )
  }
  dispose() {
    this.key.fill(0)
  }
  async output(
    context: OwnerContext,
    endpoint: OwnerEndpoint,
    action: OwnerAction
  ) {
    if (this.inFlight) throw new Error("Owner request pending")
    this.inFlight = true
    try {
      const deadline = await this.deadline()
      const transcript = outputTranscript(
        this.service,
        this.epoch,
        ++this.counter,
        deadline,
        context,
        endpoint,
        action
      )
      const reply = await this.send("/api/v1/owner/output", transcript)
      if (
        !reply ||
        typeof reply !== "object" ||
        !("intent_accepted" in reply) ||
        reply.intent_accepted !== true ||
        !("physical_confirmed" in reply) ||
        reply.physical_confirmed !== false ||
        !("endpoint" in reply) ||
        reply.endpoint !== endpoint.endpoint
      )
        throw new Error("Command not confirmed")
    } finally {
      this.inFlight = false
    }
  }
  private async deadline() {
    const response = await fetch("/api/v1/status", {
      cache: "no-store",
      credentials: "omit",
      redirect: "error",
      signal: AbortSignal.timeout(2500),
    })
    if (!response.ok) throw new Error("Controller unavailable")
    const status: unknown = await response.json()
    if (
      !status ||
      typeof status !== "object" ||
      !("captured_ms" in status) ||
      typeof status.captured_ms !== "number" ||
      !Number.isSafeInteger(status.captured_ms) ||
      status.captured_ms < 0
    )
      throw new Error("Controller time unavailable")
    const deadline = BigInt(status.captured_ms) + 4000n
    if (deadline >= this.expires)
      throw new Error("Owner proof expired; reconnect")
    return deadline
  }
  private async send(path: string, transcript: Uint8Array<ArrayBuffer>) {
    const tag = ownerTag(this.key, transcript)
    const wire = new Uint8Array(transcript.length + tag.length)
    wire.set(transcript)
    wire.set(tag, transcript.length)
    const reply = await fetch(path, {
      method: "POST",
      body: wire,
      headers: { "Content-Type": "application/octet-stream" },
      credentials: "omit",
      cache: "no-store",
      redirect: "error",
      signal: AbortSignal.timeout(5000),
    })
    if (!reply.ok)
      throw new Error("Owner request rejected or result unknown; read status")
    return (await reply.json()) as unknown
  }
  async request(operation: ProfileOperation, json = "", token?: PreviewToken) {
    if (this.inFlight) throw new Error("Owner request pending")
    this.inFlight = true
    try {
      const deadline = await this.deadline()
      const transcript = profileTranscript(
        this.service,
        this.epoch,
        ++this.counter,
        deadline,
        operation,
        json,
        token
      )
      const r = decodeProfileReply(
        await this.send("/api/v1/owner/profile", transcript)
      )
      if (r.owner !== undefined) r.owner = decodeOwnerContext(r.owner)
      return r
    } finally {
      this.inFlight = false
    }
  }
}
