import { afterEach, describe, expect, it, vi } from "vitest"
import { decodeLocalStatus, readLocalObservation } from "./native-local-status"

describe("local HTTP status", () => {
  it("uses the current device frame", () => {
    const rows = decodeLocalStatus({
      kind: "bloomml.native-status", schema_version: 1, generation: 1,
      cycle: { input: { measurements: {
        air_temperature_c: { status: "fresh", value: 24, age_ms: 0 },
        relative_humidity_pct: { status: "fresh", value: 55, age_ms: 0 },
        co2_ppm: { status: "fresh", value: 600, age_ms: 0 },
      } }, decision: null, io_status: "ok" },
      supervisor: { mode: "boot_locked", output_ready: false },
      outputs: null, health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
    })
    expect(rows[0].rows.map(row => row.value)).toEqual(["24 °C", "55 %", "600 ppm"])
  })

  it("rejects unrelated or incomplete responses", () => {
    for (const value of [null, {}, { kind: "bloomml.native-status", schema_version: 1, generation: 1 }])
      expect(() => decodeLocalStatus(value)).toThrow()
  })
})

describe("serialized local observation", () => {
  const validStatus = {
    kind: "bloomml.native-status", schema_version: 1, generation: 1,
    cycle: { input: null, decision: null, io_status: "ok" },
    supervisor: { mode: "boot_locked", output_ready: false },
    outputs: null, health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
  }
  const validMeters = { kind: "bloomml.shelly-meters", schema_version: 1, channels: [] }
  const json = (value: unknown) => new Response(JSON.stringify(value), {
    headers: { "Content-Type": "application/json" },
  })
  afterEach(() => vi.unstubAllGlobals())

  it("waits for status before starting meters and publishes in order", async () => {
    let finishStatus!: (response: Response) => void
    const fetch = vi.fn()
      .mockImplementationOnce(() => new Promise<Response>(resolve => { finishStatus = resolve }))
      .mockResolvedValueOnce(json(validMeters))
    vi.stubGlobal("fetch", fetch)
    const order: string[] = []
    const result = readLocalObservation(new AbortController().signal,
      rows => { expect(rows).not.toBeNull(); order.push("status") },
      rows => { expect(rows).toEqual([]); order.push("meters") })
    expect(fetch).toHaveBeenCalledTimes(1)
    finishStatus(json(validStatus))
    await result
    expect(fetch.mock.calls.map(args => args[0])).toEqual(["/api/v1/status", "/api/v1/shelly"])
    expect(order).toEqual(["status", "meters"])
    expect(fetch.mock.calls.every(args => args[1].method === "GET")).toBe(true)
  })

  it("clears both frames and skips the second request if status fails", async () => {
    const fetch = vi.fn().mockRejectedValue(new Error("offline"))
    vi.stubGlobal("fetch", fetch)
    const status = vi.fn()
    const meters = vi.fn()
    await readLocalObservation(new AbortController().signal, status, meters)
    expect(fetch).toHaveBeenCalledTimes(1)
    expect(status).toHaveBeenCalledWith(null)
    expect(meters).toHaveBeenCalledWith(null)
  })

  it("retains the fresh status and invalidates only the meters on meter failure", async () => {
    const fetch = vi.fn().mockResolvedValueOnce(json(validStatus)).mockRejectedValueOnce(new Error("offline"))
    vi.stubGlobal("fetch", fetch)
    const status = vi.fn()
    const meters = vi.fn()
    await readLocalObservation(new AbortController().signal, status, meters)
    expect(status).toHaveBeenCalledTimes(1)
    expect(status.mock.calls[0][0]).not.toBeNull()
    expect(meters).toHaveBeenCalledWith(null)
  })

  it("does not start meters or publish after the observation is cancelled", async () => {
    let finish!: (response: Response) => void
    const fetch = vi.fn().mockImplementationOnce(() => new Promise<Response>(resolve => { finish = resolve }))
    vi.stubGlobal("fetch", fetch)
    const controller = new AbortController()
    const status = vi.fn()
    const meters = vi.fn()
    const result = readLocalObservation(controller.signal, status, meters)
    controller.abort()
    finish(json(validStatus))
    await result
    expect(fetch).toHaveBeenCalledTimes(1)
    expect(status).not.toHaveBeenCalled()
    expect(meters).not.toHaveBeenCalled()
  })

  it("discards a late meter result after cancellation", async () => {
    const controller = new AbortController()
    const fetch = vi.fn().mockResolvedValueOnce(json(validStatus)).mockImplementationOnce(() => {
      controller.abort()
      return Promise.resolve(json(validMeters))
    })
    vi.stubGlobal("fetch", fetch)
    const status = vi.fn()
    const meters = vi.fn()
    await readLocalObservation(controller.signal, status, meters)
    expect(status).toHaveBeenCalledTimes(1)
    expect(meters).not.toHaveBeenCalled()
  })
})
