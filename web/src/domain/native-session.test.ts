import { afterEach, describe, expect, it, vi } from "vitest"
import { nativeSession, validNativePassword } from "./native-session"

afterEach(() => vi.unstubAllGlobals())

describe("native session", () => {
  it("uses byte bounds matching the native verifier", () => {
    expect(validNativePassword("a".repeat(15))).toBe(false)
    expect(validNativePassword("a".repeat(16))).toBe(true)
    expect(validNativePassword("ą".repeat(32))).toBe(true)
    expect(validNativePassword("ą".repeat(33))).toBe(false)
  })

  it("never sends credentials over HTTP", async () => {
    vi.stubGlobal("window", { location: { protocol: "http:" } })
    const fetch = vi.fn()
    vi.stubGlobal("fetch", fetch)
    await expect(nativeSession("login", "a".repeat(16))).rejects.toThrow("HTTPS required")
    expect(fetch).not.toHaveBeenCalled()
  })

  it("sends a single bounded same-origin request without JS token storage", async () => {
    vi.stubGlobal("window", { location: { protocol: "https:" } })
    const fetch = vi.fn().mockImplementation(async () =>
      new Response('{"ok":true}', { headers: { "content-type": "application/json" } }))
    vi.stubGlobal("fetch", fetch)
    await nativeSession("login", "a".repeat(16))
    expect(fetch).toHaveBeenCalledTimes(1)
    expect(fetch).toHaveBeenCalledWith("/api/v1/login", expect.objectContaining({
      method: "POST", credentials: "same-origin", redirect: "error", body: "a".repeat(16),
    }))
    await nativeSession("logout")
    expect(fetch).toHaveBeenLastCalledWith("/api/v1/logout", expect.objectContaining({
      method: "POST", body: undefined,
    }))
  })

  it("does not claim authentication on failure or malformed response", async () => {
    vi.stubGlobal("window", { location: { protocol: "https:" } })
    const fetch = vi.fn().mockResolvedValueOnce(new Response("", { status: 401 }))
      .mockResolvedValueOnce(new Response('{"ok":false}', {
        headers: { "content-type": "application/json" },
      }))
    vi.stubGlobal("fetch", fetch)
    await expect(nativeSession("login", "a".repeat(16))).rejects.toThrow()
    await expect(nativeSession("login", "a".repeat(16))).rejects.toThrow()
    expect(fetch).toHaveBeenCalledTimes(2)
  })
})
