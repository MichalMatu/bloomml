import { parseShellyAddress } from "./native-output-address"

export const profileOps = {
  status: 0,
  preview: 1,
  quiesce: 4,
  resume: 5,
  observeShelly: 8,
  enrollShelly: 9,
  applyAndSave: 10,
  confirmRfOff: 12,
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
  operator_off_observed: boolean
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
const u64max = (1n << 64n) - 1n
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
export function profileRequest(
  operation: ProfileOperation,
  json = "",
  token?: PreviewToken
) {
  const body = encoder.encode(json)
  const needsPreview = operation === "applyAndSave" || operation === "preview"
  if (
    body.length > 32768 ||
    ["preview", "observeShelly", "enrollShelly", "confirmRfOff"].includes(
      operation
    ) !== Boolean(body.length) ||
    ((operation === "observeShelly" || operation === "enrollShelly") &&
      !/^[0-9a-f]{24}$/i.test(json)) ||
    (operation === "confirmRfOff" && !/^[1-3]$/.test(json)) ||
    needsPreview !== Boolean(token)
  )
    throw new Error("Invalid configuration request")
  const base = token?.base_generation ?? 0
  const crc = token?.candidate_crc32 ?? 0
  if (!unsigned32(base) || !unsigned32(crc))
    throw new Error("Invalid preview token")
  const result = new Uint8Array(9 + body.length)
  const view = new DataView(result.buffer)
  view.setUint8(0, profileOps[operation])
  view.setUint32(1, base)
  view.setUint32(5, crc)
  result.set(body, 9)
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
      typeof e.operator_off_observed !== "boolean" ||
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
export function outputRequest(
  context: OwnerContext,
  endpoint: OwnerEndpoint,
  action: OwnerAction
) {
  const c = decodeOwnerContext(context)
  if (
    c.endpoints.find((row) => row.endpoint === endpoint.endpoint) !== endpoint
  )
    throw new Error("Output binding changed")
  const values = [
    c.boot_id,
    c.configuration_generation,
    endpoint.lifecycle_generation,
    endpoint.revision,
  ].map(BigInt)
  if (values.slice(0, 3).some((value) => value === 0n))
    throw new Error("Output context unavailable")
  const wire = new Uint8Array(36)
  const view = new DataView(wire.buffer)
  values.forEach((value, index) => view.setBigUint64(index * 8, value))
  view.setUint16(32, endpoint.endpoint)
  view.setUint8(34, endpoint.role)
  view.setUint8(35, ({ auto: 0, off: 1, on: 2 } as const)[action])
  return wire
}

async function send(
  path: string,
  body: Uint8Array<ArrayBuffer>,
  signal?: AbortSignal
) {
  const timeout = AbortSignal.timeout(5000)
  const reply = await fetch(path, {
    method: "POST",
    body,
    headers: { "Content-Type": "application/octet-stream" },
    credentials: "omit",
    cache: "no-store",
    redirect: "error",
    signal: signal ? AbortSignal.any([signal, timeout]) : timeout,
  })
  if (!reply.ok)
    throw new Error("Controller request rejected or result unknown")
  return (await reply.json()) as unknown
}

export async function requestConfiguration(
  operation: ProfileOperation,
  json = "",
  token?: PreviewToken,
  signal?: AbortSignal
) {
  const reply = decodeProfileReply(
    await send(
      "/api/v1/configuration",
      profileRequest(operation, json, token),
      signal
    )
  )
  if (reply.owner !== undefined) reply.owner = decodeOwnerContext(reply.owner)
  return reply
}

export async function requestOutput(
  context: OwnerContext,
  endpoint: OwnerEndpoint,
  action: OwnerAction
) {
  const reply = await send(
    "/api/v1/output/control",
    outputRequest(context, endpoint, action)
  )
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
    throw new Error("Output command result unconfirmed")
}
