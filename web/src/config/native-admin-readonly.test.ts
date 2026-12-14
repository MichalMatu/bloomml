import type { IncomingMessage, ServerResponse } from "node:http"
import { describe, expect, it, vi } from "vitest"
import {
  controllerOrigin,
  readonlyControllerMiddleware,
} from "../../dev/native-admin-readonly"

describe("native-admin local read-only bridge", () => {
  function request(
    url: string,
    method = "GET",
    headers: Record<string, string | undefined> = {},
    remoteAddress = "127.0.0.1"
  ) {
    const req = {
      url,
      method,
      headers: { host: "localhost:5174", ...headers },
      socket: { remoteAddress },
    } as unknown as IncomingMessage
    const res = { statusCode: 0, setHeader: vi.fn(), end: vi.fn() }
    const next = vi.fn()
    return { req, res, next }
  }
  async function run(
    url: string,
    options: {
      method?: string
      headers?: Record<string, string | undefined>
      remote?: string
      response?: Response
      failure?: boolean
    } = {}
  ) {
    const r = request(url, options.method, options.headers, options.remote)
    const upstream = vi.fn<typeof fetch>()
    if (options.failure) upstream.mockRejectedValue(new Error("offline"))
    else
      upstream.mockResolvedValue(
        options.response ?? Response.json({ generation: 1 })
      )
    await readonlyControllerMiddleware("http://192.168.1.10", upstream)(
      r.req,
      r.res as unknown as ServerResponse,
      r.next
    )
    return { ...r, upstream }
  }
  it("accepts only private IPv4 HTTP origins", () => {
    expect(controllerOrigin("http://192.168.1.10")).toBe("http://192.168.1.10")
    for (const value of [
      "https://192.168.1.10",
      "http://example.com",
      "http://127.0.0.1",
      "http://192.168.1.10:81",
      "http://192.168.1.10/api",
      "http://user@192.168.1.10",
      "http://192.168.1.10/?x=1",
    ])
      expect(() => controllerOrigin(value)).toThrow()
  })
  it.each([
    "/api/v1/status",
    "/api/v1/shelly",
    "/api/v1/network/scan",
    "/api/v1/ble/discovery",
  ])("forwards a read without credentials: %s", async (path) => {
    const r = await run(path, {
      headers: { cookie: "secret", authorization: "secret" },
    })
    expect(r.res.statusCode).toBe(200)
    expect(r.upstream).toHaveBeenCalledWith(
      "http://192.168.1.10" + path,
      expect.objectContaining({
        method: "GET",
        headers: { Accept: "application/json" },
        credentials: "omit",
        redirect: "error",
      })
    )
  })
  it("forwards only bounded explicit Shelly lookup headers on the meter route", async () => {
    const header = "x-bloomml-shelly-locators"
    const locator = "shelly:192.168.1.20:0"
    const ok = await run("/api/v1/shelly", { headers: { [header]: locator } })
    expect(ok.res.statusCode).toBe(200)
    expect(ok.upstream).toHaveBeenCalledWith(
      "http://192.168.1.10/api/v1/shelly",
      expect.objectContaining({
        method: "GET",
        headers: {
          Accept: "application/json",
          "X-BloomML-Shelly-Locators": locator,
        },
      })
    )
    for (const [path, value] of [
      ["/api/v1/status", locator],
      ["/api/v1/shelly", "shelly:8.8.8.8:0"],
      ["/api/v1/shelly", locator + ",bad"],
      ["/api/v1/shelly", Array(7).fill(locator).join(",")],
      ["/api/v1/shelly", "x".repeat(193)],
    ]) {
      const bad = await run(path, { headers: { [header]: value } })
      expect(bad.res.statusCode).toBe(403)
      expect(bad.upstream).not.toHaveBeenCalled()
    }
  })
  it("forwards release identity read-only", async () => {
    const r = await run("/api/v1/release")
    expect(r.res.statusCode).toBe(200)
    expect(r.upstream).toHaveBeenCalledWith(
      "http://192.168.1.10/api/v1/release",
      expect.objectContaining({ method: "GET", credentials: "omit" })
    )
  })
  it("never grants network setup authority", async () => {
    const r = await run("/api/v1/network", {
      response: Response.json({
        setup_access: true,
        configuration_available: true,
        sta_ip: "192.168.1.10",
      }),
    })
    expect(JSON.parse(r.res.end.mock.calls[0][0])).toEqual({
      setup_access: false,
      configuration_available: false,
      sta_ip: "192.168.1.10",
    })
  })
  it.each([
    ["/api/v1/status", "POST"],
    ["/api/v1/release", "POST"],
    ["/api/v1/ble/discovery", "POST"],
    ["/api/v1/network/config", "GET"],
    ["/api/v1/network/config", "POST"],
    ["/api/v1/network/scan", "POST"],
    ["/api/v1/sockets", "GET"],
    ["/api/v1/status?x=1", "GET"],
  ])("blocks %s %s without contacting the device", async (path, method) => {
    const r = await run(path, { method })
    expect(r.res.statusCode).toBe(403)
    expect(r.upstream).not.toHaveBeenCalled()
  })
  it("blocks non-local callers, mismatched origins and GET bodies", async () => {
    for (const options of [
      { remote: "192.168.1.20" },
      { headers: { host: "example.com" } },
      { headers: { origin: "http://localhost:9000" } },
      { headers: { "content-length": "1" } },
    ]) {
      const r = await run("/api/v1/status", options)
      expect(r.res.statusCode).toBe(403)
      expect(r.upstream).not.toHaveBeenCalled()
    }
  })
  it("returns an explicit failure, never invented measurements", async () => {
    for (const options of [
      { failure: true },
      { response: new Response("<html/>") },
      { response: Response.json({ value: "x".repeat(65537) }) },
    ]) {
      const r = await run("/api/v1/status", options)
      expect(r.res.statusCode).toBe(502)
    }
  })
  it("forwards bounded history without granting file or mutation access", async () => {
    const path = "/api/v1/history/recent"
    const raw = '{"t":"s","v":3,"u":10}\n'
    const response = new Response(raw, {
      headers: { "content-type": "application/x-ndjson" },
    })
    const ok = await run(path, { response })
    expect(ok.res.statusCode).toBe(200)
    expect(ok.res.end.mock.calls[0][0].toString()).toBe(raw)
    expect(ok.upstream).toHaveBeenCalledWith(
      "http://192.168.1.10" + path,
      expect.objectContaining({
        method: "GET",
        headers: { Accept: "application/x-ndjson" },
        credentials: "omit",
      })
    )
    for (const [url, method] of [
      [path, "POST"],
      [path + "?file=secret", "GET"],
      [path + "/../config", "GET"],
    ]) {
      const bad = await run(url, { method })
      expect(bad.res.statusCode).toBe(403)
      expect(bad.upstream).not.toHaveBeenCalled()
    }
    const notReady = await run(path, {
      response: new Response("", { status: 503 }),
    })
    expect(notReady.res.statusCode).toBe(503)
    const large = await run(path, {
      response: new Response("x".repeat(16385), {
        headers: { "content-type": "application/x-ndjson" },
      }),
    })
    expect(large.res.statusCode).toBe(502)
  })
  it("forwards only bounded history cursor headers on the existing read route", async () => {
    const path = "/api/v1/history/recent"
    const header = "x-bloomml-history-cursor"
    const cursor = "catalog:start"
    const ok = await run(path, {
      headers: { [header]: cursor, authorization: "not-forwarded" },
      response: new Response('{"id":"00000000"}\n', { headers: {
        "content-type": "application/x-ndjson",
        "X-BloomML-History-Page": cursor,
        "X-BloomML-History-Older": "end",
      }}),
    })
    expect(ok.res.statusCode).toBe(200)
    expect(ok.upstream).toHaveBeenCalledWith(
      "http://192.168.1.10" + path,
      expect.objectContaining({ method: "GET", credentials: "omit", headers: {
        Accept: "application/x-ndjson",
        "X-BloomML-History-Cursor": cursor,
      }})
    )
    expect(ok.res.setHeader).toHaveBeenCalledWith("X-BloomML-History-Page", cursor)
    expect(ok.res.setHeader).toHaveBeenCalledWith("X-BloomML-History-Older", "end")
    for (const [url, value] of [[path, "../file"], ["/api/v1/status", cursor]]) {
      const bad = await run(url, { headers: { [header]: value } })
      expect(bad.res.statusCode).toBe(403)
      expect(bad.upstream).not.toHaveBeenCalled()
    }
    const unconfirmed = await run(path, {
      headers: { [header]: cursor },
      response: new Response("", { headers: { "content-type": "application/x-ndjson" } }),
    })
    expect(unconfirmed.res.statusCode).toBe(502)
  })
  it("keeps owner routes disabled unless explicitly enabled", async () => {
    const r = await run("/api/v1/owner/profile", { method: "POST" })
    expect(r.res.statusCode).toBe(403)
    expect(r.upstream).not.toHaveBeenCalled()
  })
  it("forwards only a bounded same-origin binary owner request when opted in", async () => {
    const path = "/api/v1/owner/profile"
    const bytes = Buffer.alloc(96, 7)
    for (const scenario of [
      "valid",
      "origin",
      "type",
      "length",
      "transfer",
      "remote",
    ]) {
      const headers = {
        origin:
          scenario === "origin"
            ? "http://localhost:9000"
            : "http://localhost:5174",
        "content-type":
          scenario === "type" ? "application/json" : "application/octet-stream",
        "content-length":
          scenario === "length" ? "33000" : String(bytes.length),
        "transfer-encoding": scenario === "transfer" ? "chunked" : undefined,
        authorization: "must-not-forward",
        cookie: "must-not-forward",
      }
      const r = request(
        path,
        "POST",
        headers,
        scenario === "remote" ? "192.168.1.20" : "127.0.0.1"
      )
      Object.defineProperty(r.req, Symbol.asyncIterator, {
        value: async function* () {
          yield bytes
        },
      })
      const upstream = vi.fn<typeof fetch>()
      upstream.mockResolvedValue(Response.json({ status: 3 }))
      await readonlyControllerMiddleware("http://192.168.1.10", upstream, true)(
        r.req,
        r.res as unknown as ServerResponse,
        r.next
      )
      if (scenario !== "valid") {
        expect(r.res.statusCode).toBe(403)
        expect(upstream).not.toHaveBeenCalled()
      } else {
        expect(r.res.statusCode).toBe(200)
        expect(upstream).toHaveBeenCalledOnce()
        expect(upstream).toHaveBeenCalledWith(
          "http://192.168.1.10" + path,
          expect.objectContaining({
            method: "POST",
            headers: {
              "Content-Type": "application/octet-stream",
              Accept: "application/json",
            },
            body: bytes,
            credentials: "omit",
            redirect: "error",
          })
        )
      }
    }
  })
  it("does not intercept assets", async () => {
    const r = await run("/native-admin.html")
    expect(r.next).toHaveBeenCalledOnce()
    expect(r.upstream).not.toHaveBeenCalled()
  })
})
