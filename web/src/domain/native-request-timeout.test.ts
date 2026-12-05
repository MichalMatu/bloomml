import { afterEach, describe, expect, it, vi } from "vitest"
import { withNativeRequestTimeout } from "./native-request-timeout"
import { readNetworkStatus, saveApPassword } from "./native-network"

afterEach(() => {
  vi.useRealTimers()
  vi.restoreAllMocks()
  vi.unstubAllGlobals()
})

describe("native HTTP cancellation", () => {
  it("uses only AbortController, even without modern static AbortSignal methods", async () => {
    vi.spyOn(AbortSignal, "any").mockImplementation(() => {
      throw new Error("unsupported")
    })
    vi.spyOn(AbortSignal, "timeout").mockImplementation(() => {
      throw new Error("unsupported")
    })
    const fetchMock = vi.fn(async (_url: string, init?: RequestInit) => {
      expect(init?.signal?.aborted).toBe(false)
      if (init?.method === "POST") {
        expect(init.body).toBe("ap_password synthetic-ap")
        return new Response("Pending", { status: 202 })
      }
      return new Response(
        JSON.stringify({
          schema_version: 1,
          configured_mode: "ap",
          active_mode: "ap",
          sta_ip: null,
          ap_ip: "192.168.4.1",
          setup_access: true,
          configuration_available: true,
          ap_protected: false,
          operation: "idle",
        }),
        { headers: { "content-type": "application/json" } }
      )
    })
    vi.stubGlobal("fetch", fetchMock)
    expect(
      (await readNetworkStatus(new AbortController().signal)).setup_access
    ).toBe(true)
    await saveApPassword("synthetic-ap")
    expect(fetchMock).toHaveBeenCalledTimes(2)
  })
  it("propagates parent cancellation, including an already aborted parent", async () => {
    const parent = new AbortController()
    await withNativeRequestTimeout(
      4000,
      async (signal) => {
        parent.abort()
        expect(signal.aborted).toBe(true)
      },
      parent.signal
    )
    await withNativeRequestTimeout(
      4000,
      async (signal) => {
        expect(signal.aborted).toBe(true)
      },
      parent.signal
    )
  })
  it("keeps timeout active until the operation completes", async () => {
    vi.useFakeTimers()
    let observed: AbortSignal | undefined
    const result = withNativeRequestTimeout(4000, async (signal) => {
      observed = signal
      await new Promise<void>((resolve) =>
        signal.addEventListener("abort", () => resolve(), { once: true })
      )
    })
    await vi.advanceTimersByTimeAsync(3999)
    expect(observed?.aborted).toBe(false)
    await vi.advanceTimersByTimeAsync(1)
    await result
    expect(observed?.aborted).toBe(true)
    expect(vi.getTimerCount()).toBe(0)
  })
  it("cleans up timer and parent subscription after success or failure", async () => {
    vi.useFakeTimers()
    const parent = new AbortController()
    let observed: AbortSignal | undefined
    expect(
      await withNativeRequestTimeout(
        4000,
        async (signal) => {
          observed = signal
          return 42
        },
        parent.signal
      )
    ).toBe(42)
    parent.abort()
    expect(observed?.aborted).toBe(false)
    await expect(
      withNativeRequestTimeout(5000, async () => {
        throw new Error("failure")
      })
    ).rejects.toThrow("failure")
    expect(vi.getTimerCount()).toBe(0)
  })
})
