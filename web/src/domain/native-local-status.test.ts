import { afterEach, describe, expect, it, vi } from "vitest"
import { decodeLocalStatus, readLocalObservation } from "./native-local-status"

describe("local HTTP status", () => {
  it("uses the current device frame", () => {
    const rows = decodeLocalStatus({
      kind: "bloomml.native-status",
      schema_version: 1,
      generation: 1,
      cycle: {
        input: {
          measurements: {
            air_temperature_c: { status: "fresh", value: 24, age_ms: 0 },
            relative_humidity_pct: { status: "fresh", value: 55, age_ms: 0 },
            co2_ppm: { status: "fresh", value: 600, age_ms: 0 },
          },
        },
        decision: null,
        io_status: "ok",
      },
      supervisor: { mode: "boot_locked", output_ready: false },
      outputs: null,
      health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
    })
    expect(rows[0].rows.map((row) => row.value)).toEqual([
      "24 °C",
      "55 %",
      "600 ppm",
      "1.34 kPa",
    ])
  })

  it("keeps independent fresh CO2 when both BLE measurements are unavailable", () => {
    const rows = decodeLocalStatus({
      kind: "bloomml.native-status",
      schema_version: 1,
      generation: 1,
      cycle: {
        input: {
          measurements: {
            air_temperature_c: {
              status: "unavailable",
              value: null,
              age_ms: null,
            },
            relative_humidity_pct: {
              status: "unavailable",
              value: null,
              age_ms: null,
            },
            co2_ppm: { status: "fresh", value: 766, age_ms: 2041 },
          },
        },
        decision: null,
        io_status: "ok",
      },
      supervisor: { mode: "boot_locked", output_ready: false },
      outputs: null,
      health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
    })
    expect(rows[0].rows.map((row) => row.value)).toEqual([
      "Unavailable",
      "Unavailable",
      "766 ppm",
      "Unavailable",
    ])
  })

  it("rejects unrelated or incomplete responses", () => {
    for (const value of [
      null,
      {},
      { kind: "bloomml.native-status", schema_version: 1, generation: 1 },
    ])
      expect(() => decodeLocalStatus(value)).toThrow()
  })
})

describe("serialized local observation", () => {
  const validStatus = {
    kind: "bloomml.native-status",
    schema_version: 1,
    generation: 1,
    cycle: { input: null, decision: null, io_status: "ok" },
    supervisor: { mode: "boot_locked", output_ready: false },
    outputs: null,
    health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
  }
  const validMeters = {
    kind: "bloomml.shelly-meters",
    schema_version: 1,
    channels: [],
  }
  const json = (value: unknown) =>
    new Response(JSON.stringify(value), {
      headers: { "Content-Type": "application/json" },
    })
  afterEach(() => vi.unstubAllGlobals())

  it("waits for status before starting meters and publishes in order", async () => {
    let finishStatus!: (response: Response) => void
    const fetch = vi
      .fn()
      .mockImplementationOnce(
        () =>
          new Promise<Response>((resolve) => {
            finishStatus = resolve
          })
      )
      .mockResolvedValueOnce(json(validMeters))
    vi.stubGlobal("fetch", fetch)
    const order: string[] = []
    const result = readLocalObservation(
      new AbortController().signal,
      (rows) => {
        expect(rows).not.toBeNull()
        order.push("status")
      },
      (rows) => {
        expect(rows).toEqual([])
        order.push("meters")
      }
    )
    expect(fetch).toHaveBeenCalledTimes(1)
    finishStatus(json(validStatus))
    await result
    expect(fetch.mock.calls.map((args) => args[0])).toEqual([
      "/api/v1/status",
      "/api/v1/shelly",
    ])
    expect(order).toEqual(["status", "meters"])
    expect(fetch.mock.calls.every((args) => args[1].method === "GET")).toBe(
      true
    )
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
    const fetch = vi
      .fn()
      .mockResolvedValueOnce(json(validStatus))
      .mockRejectedValueOnce(new Error("offline"))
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
    const fetch = vi.fn().mockImplementationOnce(
      () =>
        new Promise<Response>((resolve) => {
          finish = resolve
        })
    )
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
    const fetch = vi
      .fn()
      .mockResolvedValueOnce(json(validStatus))
      .mockImplementationOnce(() => {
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

describe("local status projection wire boundary", () => {
  function frame() {
    return {
      kind: "bloomml.native-status",
      schema_version: 1,
      generation: 1,
      cycle: {
        input: {
          measurements: {
            air_temperature_c: { status: "fresh", value: 0, age_ms: 0 },
            relative_humidity_pct: {
              status: "stale",
              value: 55,
              age_ms: 31000,
            },
            co2_ppm: { status: "invalid", value: null, age_ms: 1 },
          },
        },
        decision: {
          mode: "ml_shadow",
          authoritative_ml: false,
          runtime_status: "ok",
          rule_safe: { exhaust_fan: 0 },
          ml_safe: { exhaust_fan: 0.5 },
        },
        io_status: "actuator_fault_latched",
      },
      supervisor: { mode: "boot_locked", output_ready: false },
      outputs: {
        endpoints: [
          {
            endpoint_id: 1,
            requested: { level: 0, source: "climate" },
            resolved: "off",
            attempt: null,
            last_successful_command: { state: "on", provenance: "restored" },
            physical_observation: { state: "on", independent: false },
          },
        ],
      },
      health: {
        wifi: { state: "ip_ready" },
        storage: {
          backend: "sd",
          sd_mounted: false,
          write_errors: 0,
          queue_drops: 0,
        },
        profile: {
          active_origin: "builtin_mint",
          active_generation: 0,
          stored_generation: 4,
        },
      },
      local_clock: {
        valid: false,
        unix_time_s: null,
        last_ntp_sync_unix_s: null,
      },
    }
  }

  it("preserves valid zero, stale/invalid, restored history and separate profile generations", () => {
    const rows = decodeLocalStatus(frame())
    expect(rows[0].rows.map((r) => r.value)).toEqual([
      "0 °C",
      "55 % · stale",
      "Invalid",
      "Unavailable",
    ])
    expect(rows[2].rows.at(-1)?.value).toBe("Unavailable")
    expect(rows[2].rows[3].value).toBe("ON · restored")
    expect(rows.at(-1)?.rows[2].value).toContain("active: 0 · stored: 4")
  })

  it.each([
    [
      "truthy physical flag",
      (f: ReturnType<typeof frame>) =>
        Object.assign(f.outputs.endpoints[0].physical_observation, {
          independent: "false",
        }),
    ],
    [
      "duplicate output",
      (f: ReturnType<typeof frame>) =>
        f.outputs.endpoints.push({ ...f.outputs.endpoints[0] }),
    ],
    [
      "invalid output ID",
      (f: ReturnType<typeof frame>) => {
        f.outputs.endpoints[0].endpoint_id = 65535
      },
    ],
    [
      "unbounded output request",
      (f: ReturnType<typeof frame>) => {
        f.outputs.endpoints[0].requested.level = 1.5
      },
    ],
    [
      "unknown provenance",
      (f: ReturnType<typeof frame>) => {
        f.outputs.endpoints[0].last_successful_command.provenance = "unknown"
      },
    ],
    [
      "unknown measurement state",
      (f: ReturnType<typeof frame>) => {
        f.cycle.input.measurements.air_temperature_c.status = "mystery"
      },
    ],
    [
      "nonfinite measurement",
      (f: ReturnType<typeof frame>) => {
        f.cycle.input.measurements.air_temperature_c.value = Infinity
      },
    ],
    [
      "negative measurement age",
      (f: ReturnType<typeof frame>) => {
        f.cycle.input.measurements.air_temperature_c.age_ms = -1
      },
    ],
    [
      "truthy ML authority",
      (f: ReturnType<typeof frame>) =>
        Object.assign(f.cycle.decision, { authoritative_ml: "false" }),
    ],
    [
      "contradictory Shadow authority",
      (f: ReturnType<typeof frame>) => {
        f.cycle.decision.authoritative_ml = true
      },
    ],
    [
      "truthy storage flag",
      (f: ReturnType<typeof frame>) =>
        Object.assign(f.health.storage, { sd_mounted: "false" }),
    ],
    [
      "invalid profile generation",
      (f: ReturnType<typeof frame>) => {
        f.health.profile.active_generation = -1
      },
    ],
    [
      "invalid clock flag",
      (f: ReturnType<typeof frame>) =>
        Object.assign(f.local_clock, { valid: "false" }),
    ],
    [
      "invalid clock time",
      (f: ReturnType<typeof frame>) =>
        Object.assign(f.local_clock, { valid: true, unix_time_s: 1 }),
    ],
  ] as const)(
    "rejects %s instead of displaying malformed evidence",
    (_name, mutate) => {
      const input = frame()
      mutate(input)
      expect(() => decodeLocalStatus(input)).toThrow()
    }
  )

  it("accepts independent physical evidence only with a real boolean true", () => {
    const input = frame()
    input.outputs.endpoints[0].physical_observation.independent = true
    expect(decodeLocalStatus(input)[2].rows.at(-1)?.value).toBe(
      "ON · independent"
    )
  })
})
