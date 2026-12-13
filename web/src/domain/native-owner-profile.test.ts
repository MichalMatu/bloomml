import { outputTranscript, decodeOwnerContext } from "./native-owner-profile"
import { describe, expect, it } from "vitest"
import {
  parseOwnerGrant,
  profileTranscript,
  localTrustedOrigin,
  decodeProfileReply,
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
  it("only imports exact physical grant on the local trusted origin", () => {
    expect(
      localTrustedOrigin({ protocol: "http:", hostname: "127.0.0.1" })
    ).toBe(true)
    expect(
      localTrustedOrigin({ protocol: "http:", hostname: "192.168.1.1" })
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
      outputTranscript(1n, 2n, 4n, 4000n, context, endpoint, "on")
    ).toThrow()
  })
})
