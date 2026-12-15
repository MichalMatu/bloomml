import { afterEach, describe, expect, it, vi } from "vitest"
import {
  decodeOwnerContext,
  decodeProfileReply,
  outputRequest,
  profileRequest,
  requestConfiguration,
  requestOutput,
} from "./native-owner-profile"

const context = {
  boot_id: "1",
  configuration_generation: "2",
  endpoints: [
    {
      endpoint: 4,
      role: 0,
      locator: 1,
      min_on_ms: 0,
      min_off_ms: 0,
      lifecycle_generation: "3",
      revision: "0",
      manual: false,
      requested_on: false,
      admitted: true,
    },
  ],
}

afterEach(() => vi.unstubAllGlobals())

describe("local controller requests", () => {
  it("encodes only the operation, preview token and UTF-8 body", () => {
    const save = profileRequest("applyAndSave", "", {
      base_generation: 3,
      candidate_crc32: 7,
    })
    expect([...save]).toEqual([10, 0, 0, 0, 3, 0, 0, 0, 7])
    const preview = profileRequest("preview", '{"name":"ą"}', {
      base_generation: 2,
      candidate_crc32: 0,
    })
    expect(preview[0]).toBe(1)
    expect(new DataView(preview.buffer).getUint32(1)).toBe(2)
    expect(new TextDecoder().decode(preview.slice(9))).toBe('{"name":"ą"}')
    expect(() => profileRequest("applyAndSave")).toThrow()
    expect(() => profileRequest("status", "{}")).toThrow()
  })

  it("keeps output binding and revision on the wire", () => {
    const wire = outputRequest(context, context.endpoints[0], "on")
    const view = new DataView(wire.buffer)
    expect(wire.length).toBe(36)
    expect([0, 8, 16, 24].map((offset) => view.getBigUint64(offset))).toEqual([
      1n,
      2n,
      3n,
      0n,
    ])
    expect([...wire.slice(32)]).toEqual([0, 4, 0, 2])
    expect(() =>
      outputRequest(context, { ...context.endpoints[0] }, "off")
    ).toThrow()
    expect(() =>
      decodeOwnerContext({
        ...context,
        endpoints: [...context.endpoints, ...context.endpoints],
      })
    ).toThrow()
  })

  it("requests automatic identity only for an exact private Shelly locator", () => {
    const locator = "shelly:192.168.1.20:0"
    expect(
      new TextDecoder().decode(profileRequest("enrollShelly", locator).slice(9))
    ).toBe(locator)
    expect(() => profileRequest("observeShelly", "clear")).toThrow()
    expect(() =>
      profileRequest("observeShelly", "c0a801140211223344550400")
    ).toThrow()
    expect(() => profileRequest("observeShelly", "shelly:8.8.8.8:0")).toThrow()
  })

  it("uses the configuration and output routes without credentials", async () => {
    const reply = {
      status: 3,
      result: 0,
      failure: 0,
      operation_accepted: false,
      runtime_quiesced: true,
      automation_requested: false,
      fault_locked: false,
      preview: {
        valid: false,
        base_generation: 0,
        candidate_generation: 0,
        candidate_crc32: 0,
        status: 0,
      },
      active: {
        generation: 0,
        neutral_ram: false,
        fingerprint: 0,
        stored_generation: 0,
      },
      physical_confirmed: false,
    }
    const fetch = vi
      .fn()
      .mockResolvedValueOnce(Response.json(reply))
      .mockResolvedValueOnce(
        Response.json({
          endpoint: 4,
          intent_accepted: true,
          physical_confirmed: false,
        })
      )
    vi.stubGlobal("fetch", fetch)
    expect(await requestConfiguration("status")).toEqual(reply)
    await requestOutput(context, context.endpoints[0], "off")
    expect(
      fetch.mock.calls.map(([url, options]) => [url, options.credentials])
    ).toEqual([
      ["/api/v1/configuration", "omit"],
      ["/api/v1/output/control", "omit"],
    ])
    expect(() =>
      decodeProfileReply({ ...reply, physical_confirmed: true })
    ).toThrow()
  })
})
