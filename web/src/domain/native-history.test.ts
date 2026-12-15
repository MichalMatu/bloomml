import { historySeries } from "./native-history"
import { afterEach, describe, expect, it, vi } from "vitest"
import { collectNativeHistory, readNativeHistory, readReadyNativeHistory, validHistoryCursor } from "./native-history-client"
import {
  HISTORY_MAX_PAGE_BYTES,
  parseHistoryPage,
  projectHistorySample,
} from "./native-history"

const record = {
  t: "s",
  v: 3,
  u: 123456,
  x: 1788292800,
  scd: [1, 1, 24.25, 59.5, 721, 4050],
  tp: [1, 23.8, 71, 15000],
  xm: [1, 25.1, 55, 5000],
}

describe("existing SD history projection", () => {
  it("uses only actual source-specific fields", () => {
    expect(projectHistorySample(record)).toEqual({
      uptimeMs: 123456,
      unixSeconds: 1788292800,
      scdTemperature: 24.25,
      scdHumidity: 59.5,
      co2: 721,
      tpTemperature: 23.8,
      tpHumidity: 71,
      xiaomiTemperature: 25.1,
      xiaomiHumidity: 55,
      consumedTemperature: null,
      consumedHumidity: null,
      consumedCo2: null,
      consumedOutsideTemperature: null,
      consumedOutsideHumidity: null,
      activeHumidityTarget: null,
      activeVpdTarget: null,
      activeCo2Target: null,
      activeTemperatureTarget: null,
      ruleHeating: null,
      ruleExhaust: null,
      ruleHumidifier: null,
      shadowHumidifier: null,
      shadowExhaust: null,
      shadowHeating: null,
      commandHeating: null,
      commandExhaust: null,
      commandCooling: null,
      commandHumidifier: null,
      commandDehumidifier: null,
      commandCo2Doser: null,
    })
  })
  it("keeps unavailable, stale and invalid channels as gaps", () => {
    expect(
      projectHistorySample({
        ...record,
        x: 0,
        scd: [1, 0, 24, 50, 700, 0],
        tp: [1, 24, 50, 30000],
        xm: [1, 24, 120, 0],
      })
    ).toMatchObject({
      unixSeconds: null,
      scdTemperature: null,
      scdHumidity: null,
      co2: null,
      tpTemperature: null,
      tpHumidity: null,
      xiaomiTemperature: 24,
      xiaomiHumidity: null,
    })
  })
  it("distinguishes consumed temperature, target, decisions and command projection", () => {
    const current = {
      ...record,
      cl: [1, 23.2, 1, 24.5, 0.5, 0.25],
      ml: [1, 0, 0, 0.4, 0, 0.2, 0],
      c: [0, 1, 0, 0, 1, 0, 0, 0, 0, 0],
      ek: 1,
    }
    expect(projectHistorySample(current)).toMatchObject({
      consumedTemperature: 23.2,
      activeTemperatureTarget: 24.5,
      ruleHeating: 50,
      ruleExhaust: 40,
      shadowExhaust: 20,
      shadowHeating: 25,
      commandHeating: 100,
      commandExhaust: null,
    })
    expect(
      projectHistorySample({
        ...current,
        cl: [0, 0, 0, 0, 0, 0],
        ml: [0, 0, 0, 0, 0, 0, 0],
        ek: 0,
      })
    ).toMatchObject({
      consumedTemperature: null,
      activeTemperatureTarget: null,
      shadowHeating: null,
      shadowExhaust: null,
      commandHeating: null,
    })
  })
  it("projects existing humidity decisions and all command roles without inferring feedback", () => {
    const current = {
      ...record,
      cl: [1, 23, 1, 24, 0, 0],
      ml: [1, 0, 0, 0, 0.75, 0, 0.25],
      c: [0, 1, 0, 0, 0.125, 0.25, 0.375, 0.5, 0.75, 1],
      ek: 63,
    }
    expect(projectHistorySample(current)).toMatchObject({
      ruleHumidifier: 75,
      shadowHumidifier: 25,
      commandHeating: 12.5,
      commandCooling: 25,
      commandExhaust: 37.5,
      commandHumidifier: 50,
      commandDehumidifier: 75,
      commandCo2Doser: 100,
    })
    expect(projectHistorySample({ ...current, ek: 8, ml: [0, 0, 0, 0, 0.75, 0, 0.25] })).toMatchObject({
      shadowHumidifier: null,
      commandCooling: null,
      commandHumidifier: 50,
      commandDehumidifier: null,
      commandCo2Doser: null,
    })
    expect(projectHistorySample({ ...current, cl: undefined, ek: 64 })).toMatchObject({
      ruleHumidifier: null,
      shadowHumidifier: null,
      commandCooling: null,
      commandHumidifier: null,
      commandDehumidifier: null,
      commandCo2Doser: null,
    })
  })
  it("reads valid same-cycle joint inputs and exclusive humidity targets", () => {
    const current = {
      ...record,
      cl: [1, 23, 1, 24, 0, 0],
      cg: [95, 57.5, 721, 20.25, 49, 60, 0, 700],
    }
    expect(projectHistorySample(current)).toMatchObject({
      consumedHumidity: 57.5, consumedCo2: 721,
      consumedOutsideTemperature: 20.25, consumedOutsideHumidity: 49,
      activeHumidityTarget: 60, activeVpdTarget: null, activeCo2Target: 700,
    })
    expect(projectHistorySample({ ...current, cg: [32, 57.5, 721, 20.25, 49, 60, 1.2, 700] })).toMatchObject({
      consumedHumidity: null, consumedCo2: null, activeHumidityTarget: null,
      activeVpdTarget: 1.2, activeCo2Target: null,
    })
    expect(projectHistorySample({ ...current, cg: [48, 57.5, 721, 20.25, 49, 60, 1.2, 700] })).toMatchObject({
      activeHumidityTarget: null, activeVpdTarget: null,
    })
    for (const invalid of [{ ...current, cl: undefined }, { ...current, cg: [128, 57.5, 721, 20.25, 49, 60, 1.2, 700] }]) {
      expect(projectHistorySample(invalid)).toMatchObject({ consumedHumidity: null, activeVpdTarget: null })
    }
  })
  it("rejects unknown schemas and invalid uptime", () => {
    expect(projectHistorySample({ ...record, v: 2 })).toBeNull()
    expect(projectHistorySample({ ...record, u: -1 })).toBeNull()
  })
  it("distinguishes session boundaries, health, samples and malformed gaps", () => {
    const page =
      [
        JSON.stringify({ t: "session", schema: "growbox-log-v3" }),
        JSON.stringify(record),
        "{bad",
        JSON.stringify({ t: "h", v: 3 }),
      ].join("\n") + "\n"
    expect(parseHistoryPage(page).map((r) => r.kind)).toEqual([
      "session",
      "sample",
      "gap",
      "health",
    ])
  })
  it("rejects truncated or oversized pages", () => {
    expect(() => parseHistoryPage(JSON.stringify(record))).toThrow()
    expect(() =>
      parseHistoryPage("x".repeat(HISTORY_MAX_PAGE_BYTES) + "\n")
    ).toThrow()
    expect(parseHistoryPage("")).toEqual([])
  })
})

describe("history range and discontinuity", () => {
  const page = (times: number[]) =>
    parseHistoryPage(
      times.map((u) => JSON.stringify({ ...record, u })).join("\n") + "\n"
    )
  it("breaks the series over long gaps and filters the selected range", () => {
    const records = page([0, 10000, 20000, 90000])
    expect(historySeries(records, "co2", Infinity).map((p) => p.y)).toEqual([
      721,
      721,
      721,
      null,
      721,
    ])
    expect(
      historySeries(records, "co2", 60000).filter((p) => p.y !== null)
    ).toEqual([{ x: 90000, y: 721 }])
  })
  it("does not join across reset or corrupt record", () => {
    expect(
      historySeries(page([10000, 20000, 1, 10001]), "co2", Infinity).map(
        (p) => p.x
      )
    ).toEqual([1, 10001])
    const [first, second] = page([0, 10000])
    expect(
      historySeries([first, { kind: "gap" }, second], "co2", Infinity).map(
        (p) => p.y
      )
    ).toEqual([721, null, 721])
  })
})

describe("bounded history cursor protocol", () => {
  afterEach(() => {
    vi.unstubAllGlobals()
  })
  it("accepts only canonical session and offset cursors", () => {
    expect(validHistoryCursor("ffffffff:2147483647")).toBe(true)
    for (const invalid of ["../file:5", "ffffffff:0", "ffffffff:01", "ffffffff:-1",
      "ffffffff:2147483648", "FFFFFFFF:5", "ffffffff:1x"])
      expect(validHistoryCursor(invalid)).toBe(false)
  })
  it("preserves recent reads and sends an older page cursor on the same read route", async () => {
    const fetchMock = vi.fn(async (_url: string, init?: RequestInit) => {
      const cursor = new Headers(init?.headers).get("X-BloomML-History-Cursor")
      return new Response(JSON.stringify(record) + "\n", {
        headers: {
          "Content-Type": "application/x-ndjson",
          "X-BloomML-History-Older": "12345678:100",
          ...(cursor ? { "X-BloomML-History-Page": cursor } : {}),
        },
      })
    })
    vi.stubGlobal("fetch", fetchMock)
    const signal = new AbortController().signal
    expect((await readNativeHistory(signal))?.olderCursor).toBe("12345678:100")
    expect(fetchMock.mock.calls[0][0]).toBe("/api/v1/history/recent")
    expect(fetchMock.mock.calls[0][1]?.headers).toEqual({ Accept: "application/x-ndjson" })
    expect((await readNativeHistory(signal, "12345678:200"))?.olderCursor).toBe("12345678:100")
    expect(fetchMock.mock.calls[1][1]?.headers).toMatchObject({
      "X-BloomML-History-Cursor": "12345678:200",
    })
    await expect(readNativeHistory(signal, "87654321:200")).rejects.toThrow("Non-progressing")
    await expect(readNativeHistory(signal, "12345678:100")).rejects.toThrow("Non-progressing")
    await expect(readNativeHistory(signal, "../file:5")).rejects.toThrow("Invalid history cursor")
    fetchMock.mockImplementationOnce(async () =>
      new Response(JSON.stringify(record) + "\n", {
        headers: { "Content-Type": "application/x-ndjson" },
      })
    )
    await expect(readNativeHistory(signal, "12345678:200")).rejects.toThrow("Unconfirmed history page")
  })
})

describe("retained SD session catalog", () => {
  afterEach(() => {
    vi.unstubAllGlobals()
  })
  it("accepts only canonical catalog and latest-session requests", () => {
    expect(validHistoryCursor("catalog:start")).toBe(true)
    expect(validHistoryCursor("catalog:00000000")).toBe(true)
    expect(validHistoryCursor("00000000:latest")).toBe(true)
    for (const invalid of ["catalog:../file", "catalog:FFFFFFFF", "catalog:start\n",
      "00000000:latest\n", "00000000:1\n", "00000000:latest/"])
      expect(validHistoryCursor(invalid)).toBe(false)
  })
  it("reads strictly increasing bounded catalog pages and opens a selected session", async () => {
    const ids = Array.from({ length: 32 }, (_, i) => i.toString(16).padStart(8, "0"))
    const signal = new AbortController().signal
    const fetchMock = vi.fn(async (_url: string, init?: RequestInit) => {
      const cursor = new Headers(init?.headers).get("X-BloomML-History-Cursor") ?? ""
      const raw = cursor.startsWith("catalog:")
        ? ids.map((id) => JSON.stringify({ id }) + "\n").join("")
        : JSON.stringify(record) + "\n"
      return new Response(raw, { headers: {
        "Content-Type": "application/x-ndjson",
        "X-BloomML-History-Page": cursor,
        "X-BloomML-History-Older": cursor.startsWith("catalog:") ? "catalog:0000001f" : "00000000:100",
      }})
    })
    vi.stubGlobal("fetch", fetchMock)
    const page = await readNativeHistory(signal, "catalog:start")
    expect(page?.sessions).toEqual(ids)
    expect(page?.olderCursor).toBe("catalog:0000001f")
    expect(page?.raw).toBe("")
    expect(page?.records).toEqual([])
    await expect(readNativeHistory(signal, "catalog:0000001f")).rejects.toThrow("Invalid session catalog")
    const selected = await readNativeHistory(signal, "00000000:latest")
    expect(selected?.olderCursor).toBe("00000000:100")
    expect(selected?.records[0].kind).toBe("sample")
    expect(selected?.sessions).toBeNull()
  })
})

describe("complete bounded SD export", () => {
  afterEach(() => {
    vi.unstubAllGlobals()
    vi.useRealTimers()
  })
  const id = "12345678"
  const header = JSON.stringify({ t: "session", schema: "growbox-log-v3", backend: "sd", sid: id }) + "\n"
  const older = header + JSON.stringify({ ...record, u: 1 }) + "\n"
  const latest = JSON.stringify({ ...record, u: 2 }) + "\n"
  const offset = new Blob([older]).size
  function mockHistory() {
    const fetchMock = vi.fn(async (_url: string, init?: RequestInit) => {
      const cursor = new Headers(init?.headers).get("X-BloomML-History-Cursor")
      const raw = cursor === "catalog:start" ? JSON.stringify({ id }) + "\n"
        : cursor === id + ":" + offset ? older : latest
      return new Response(raw, { headers: {
        "Content-Type": "application/x-ndjson",
        ...(cursor ? { "X-BloomML-History-Page": cursor } : {}),
        "X-BloomML-History-Older": cursor === "catalog:start" || cursor === id + ":" + offset
          ? "end" : id + ":" + offset,
      }})
    })
    vi.stubGlobal("fetch", fetchMock)
    return fetchMock
  }
  it("exports all pages in original record order, including the session header", async () => {
    const fetchMock = mockHistory()
    const progress = vi.fn()
    const signal = new AbortController().signal
    const blob = await collectNativeHistory(signal, { archive: true }, progress)
    expect(await blob.text()).toBe(older + latest)
    expect(progress).toHaveBeenLastCalledWith({ bytes: blob.size, sessions: 1 })
    expect(fetchMock.mock.calls.map((call) =>
      new Headers(call[1]?.headers).get("X-BloomML-History-Cursor")
    )).toEqual(["catalog:start", id + ":latest", id + ":" + offset])
    expect(await (await collectNativeHistory(signal, { session: id })).text()).toBe(older + latest)
    expect(await (await collectNativeHistory(signal, {})).text()).toBe(older + latest)
  })
  it("fails closed on a byte budget, cancellation or unconfirmed page", async () => {
    const fetchMock = mockHistory()
    const signal = new AbortController().signal
    await expect(collectNativeHistory(signal, { session: id }, undefined, 1)).rejects.toThrow("browser limit")
    const cancelled = new AbortController()
    cancelled.abort()
    await expect(collectNativeHistory(cancelled.signal, { archive: true })).rejects.toThrow("cancelled")
    fetchMock.mockImplementationOnce(async () =>
      new Response(latest, { headers: { "Content-Type": "application/x-ndjson" } }))
    await expect(collectNativeHistory(signal, {})).rejects.toThrow("Incomplete SD session")
  })
  it("does not export an incomplete or mismatched older byte range", async () => {
    const fetchMock = mockHistory()
    fetchMock.mockImplementationOnce(async () =>
      new Response(latest, { headers: {
        "Content-Type": "application/x-ndjson",
        "X-BloomML-History-Page": id + ":latest",
        "X-BloomML-History-Older": id + ":" + (offset + 1),
      }}))
    fetchMock.mockImplementationOnce(async () =>
      new Response(older, { headers: {
        "Content-Type": "application/x-ndjson",
        "X-BloomML-History-Page": id + ":" + (offset + 1),
        "X-BloomML-History-Older": "end",
      }}))
    await expect(collectNativeHistory(new AbortController().signal, { session: id })).rejects.toThrow("byte range")
  })
})


describe("shared bounded SD readiness wait", () => {
  afterEach(() => {
    vi.unstubAllGlobals()
    vi.useRealTimers()
  })
  it("keeps the selected catalog request pending beyond the old 20-attempt limit", async () => {
    vi.useFakeTimers()
    let calls = 0
    const fetchMock = vi.fn(async (_url: string, init?: RequestInit) => {
      expect(new Headers(init?.headers).get("X-BloomML-History-Cursor")).toBe("catalog:start")
      if (++calls <= 25) return new Response(null, { status: 503 })
      return new Response('{"id":"12345678"}\n', { headers: {
        "Content-Type": "application/x-ndjson",
        "X-BloomML-History-Page": "catalog:start",
        "X-BloomML-History-Older": "end",
      }})
    })
    vi.stubGlobal("fetch", fetchMock)
    const result = readReadyNativeHistory(new AbortController().signal, "catalog:start")
    const assertion = expect(result).resolves.toMatchObject({ sessions: ["12345678"], reachedStart: true })
    await vi.advanceTimersByTimeAsync(25000)
    await assertion
    expect(calls).toBe(26)
  })
  it("stops a pending wait on cancellation and bounds unsuccessful requests", async () => {
    vi.useFakeTimers()
    const fetchMock = vi.fn(async () => new Response(null, { status: 503 }))
    vi.stubGlobal("fetch", fetchMock)
    const controller = new AbortController()
    const cancelled = readReadyNativeHistory(controller.signal, "catalog:start")
    const cancellation = expect(cancelled).rejects.toThrow("cancelled")
    await vi.advanceTimersByTimeAsync(1000)
    controller.abort()
    await cancellation
    const calls = fetchMock.mock.calls.length
    await vi.advanceTimersByTimeAsync(60000)
    expect(fetchMock).toHaveBeenCalledTimes(calls)
    fetchMock.mockClear()
    const pending = readReadyNativeHistory(new AbortController().signal, "catalog:start")
    const exhaustion = expect(pending).rejects.toThrow("SD history page unavailable")
    await vi.advanceTimersByTimeAsync(60000)
    await exhaustion
    expect(fetchMock).toHaveBeenCalledTimes(60)
  })
})
