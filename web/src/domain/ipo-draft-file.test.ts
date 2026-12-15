import { describe, expect, it, vi } from "vitest"
import {
  createDefaultIpoProfile,
  MAX_IPO_IMPORT_FILE_BYTES,
  readIpoDraftFile,
} from "./ipo-profile"

describe("offline IPO file import", () => {
  it("does not read oversized files", async () => {
    const text = vi.fn()
    const result = await readIpoDraftFile({
      size: MAX_IPO_IMPORT_FILE_BYTES + 1,
      text,
    })
    expect(result.success).toBe(false)
    expect(text).not.toHaveBeenCalled()
  })

  it("allows a formatted draft at the browser limit, not a firmware upload", async () => {
    const profile = createDefaultIpoProfile()
    const raw = JSON.stringify(profile, null, 2)
    const padded =
      raw +
      " ".repeat(
        MAX_IPO_IMPORT_FILE_BYTES - new TextEncoder().encode(raw).length
      )
    const result = await readIpoDraftFile(new Blob([padded]))
    expect(result).toEqual({ success: true, profile })
  })

  it("reports a file read error without throwing or producing a profile", async () => {
    const result = await readIpoDraftFile({
      size: 12,
      text: vi.fn().mockRejectedValue(new Error("read failure")),
    })
    expect(result.success).toBe(false)
    expect(result).not.toHaveProperty("profile")
  })

  it("rejects malformed or non-draft JSON", async () => {
    const profile = createDefaultIpoProfile()
    for (const raw of [
      "{",
      JSON.stringify({ ...profile, deployment_status: "active" }),
    ]) {
      const result = await readIpoDraftFile(new Blob([raw]))
      expect(result.success).toBe(false)
      expect(result).not.toHaveProperty("profile")
    }
  })

  it("preserves UTF-8 labels and the original draft status", async () => {
    const profile = createDefaultIpoProfile()
    profile.devices[0].label = "Wewnątrz — mięta"
    const result = await readIpoDraftFile(new Blob([JSON.stringify(profile)]))
    expect(result).toEqual({ success: true, profile })
  })
})
