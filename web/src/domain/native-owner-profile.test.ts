import { outputTranscript, decodeOwnerContext } from "./native-owner-profile"
import { describe, expect, it } from "vitest"
import {
  parseOwnerGrant,
  profileTranscript,
  localOwnerOrigin,
  decodeProfileReply,
  ownerTag,
  shellyIdentityRecord,
} from "./native-owner-profile"
describe("trusted owner profile wire", () => {
  it("uses the exact firmware domain and big-endian metadata", () => {
    const wire = profileTranscript(1n, 2n, 3n, 4000n, "apply", "", {
      base_generation: 4,
      candidate_crc32: 0xabcdef01,
    })
    const domain = new TextEncoder().encode("BLOOMML-OWNER-PROFILE-V1")
    expect(wire.slice(0, domain.length)).toEqual(domain)
    const v = new DataView(wire.buffer, domain.length)
    expect([0, 8, 16, 24].map((i) => v.getBigUint64(i))).toEqual([
      1n,
      2n,
      3n,
      4000n,
    ])
    expect(v.getUint32(32)).toBe(4)
    expect(v.getUint32(36)).toBe(0xabcdef01)
    expect(v.getUint8(40)).toBe(2)
    expect(wire.length).toBe(domain.length + 41)
  })
  it("signs exactly the UTF-8 body and rejects other operation bodies", () => {
    const wire = profileTranscript(1n, 2n, 3n, 4n, "preview", '{"name":"ą"}')
    expect(new TextDecoder().decode(wire.slice(-13))).toBe('{"name":"ą"}')
    expect(() => profileTranscript(1n, 2n, 3n, 4n, "save", "{}")).toThrow()
    expect(() => profileTranscript(1n, 2n, 3n, 4n, "apply")).toThrow()
  })
  it("signs a single exact expected Shelly identity, not an arbitrary RPC", () => {
    const pin = shellyIdentityRecord(
      "shelly:192.168.1.20:0",
      "02:11:22:33:44:55",
      "4"
    )
    expect(pin).toBe("c0a801140211223344550400")
    for (const op of ["observeShelly", "enrollShelly"] as const) {
      const wire = profileTranscript(1n, 2n, 3n, 4000n, op, pin)
      expect(new TextDecoder().decode(wire.slice(-24))).toBe(pin)
      expect(() => profileTranscript(1n, 2n, 3n, 4000n, op, "clear")).toThrow()
    }
    expect(() =>
      shellyIdentityRecord("shelly:192.168.1.20:1", "02:11:22:33:44:55", "3")
    ).toThrow()
  })
  it("scopes owner UI to local HTTP without treating the address as authentication", () => {
    expect(localOwnerOrigin({ protocol: "http:", hostname: "127.0.0.1" })).toBe(
      true
    )
    expect(
      localOwnerOrigin({ protocol: "http:", hostname: "192.168.1.1" })
    ).toBe(true)
    expect(localOwnerOrigin({ protocol: "http:", hostname: "10.0.0.4" })).toBe(
      true
    )
    expect(
      localOwnerOrigin({ protocol: "http:", hostname: "172.16.0.4" })
    ).toBe(true)
    expect(localOwnerOrigin({ protocol: "http:", hostname: "8.8.8.8" })).toBe(
      false
    )
    expect(
      localOwnerOrigin({ protocol: "http:", hostname: "192.168.1.999" })
    ).toBe(false)
    expect(
      localOwnerOrigin({ protocol: "http:", hostname: "example.com" })
    ).toBe(false)
    const g = parseOwnerGrant(
      "owner_proof service=1 epoch=2 now_ms=3 expires_ms=4 key=" +
        "ab".repeat(32)
    )
    expect(g.key.length).toBe(32)
    expect(() => parseOwnerGrant("invalid")).toThrow()
    expect(() =>
      decodeProfileReply({ status: 3, physical_confirmed: true })
    ).toThrow()
  })
})

describe("owner output context", () => {
  it("uses the actual endpoint and full uint64 generation and revision", () => {
    const context = decodeOwnerContext({
      boot_id: "18446744073709551615",
      configuration_generation: "3",
      endpoints: [
        {
          endpoint: 7,
          role: 3,
          revision: "9007199254740993",
          lifecycle_generation: "2",
          manual: false,
          requested_on: false,
          admitted: true,
        },
      ],
    })
    const endpoint = context.endpoints[0]
    const wire = outputTranscript(1n, 2n, 3n, 4000n, context, endpoint, "off")
    const d = new TextEncoder().encode("BLOOMML-OWNER-OUTPUT-V1")
    const view = new DataView(wire.buffer, d.length)
    expect(wire.slice(0, d.length)).toEqual(d)
    expect(view.getBigUint64(24)).toBe(18446744073709551615n)
    expect(view.getBigUint64(48)).toBe(9007199254740993n)
    expect(view.getUint16(64)).toBe(7)
    expect(view.getUint8(66)).toBe(3)
    expect(view.getUint8(67)).toBe(1)
    endpoint.admitted = false
    expect(() =>
      outputTranscript(1n, 2n, 4n, 4000n, context, endpoint, "off")
    ).not.toThrow()
    expect(() =>
      outputTranscript(1n, 2n, 5n, 4000n, context, endpoint, "on")
    ).not.toThrow() // The authenticated controller decides admission.
  })
})

// RFC 4231 test case 1: the same HMAC implementation signs the exact
// existing transcripts on plain HTTP and loopback.
it("matches the standard HMAC-SHA256 known answer", () => {
  const tag = ownerTag(
    new Uint8Array(20).fill(0x0b),
    new TextEncoder().encode("Hi There")
  )
  expect(Array.from(tag, (x) => x.toString(16).padStart(2, "0")).join("")).toBe(
    "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"
  )
})
