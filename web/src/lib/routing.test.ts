import { describe, expect, it } from "vitest"
import { nativeAdminPage } from "./routing"

describe("native admin fragment routing", () => {
  it.each([
    "status",
    "datalogger",
    "input",
    "output",
    "processing",
    "safety",
    "network",
    "diagnostics",
    "validation",
  ])("restores %s on HTTP", (page) => {
    expect(nativeAdminPage("#" + page, true)).toBe(page)
  })
  it.each([
    "",
    "#",
    "#unknown",
    "#__proto__",
    "#constructor",
    "output",
    "#output/extra",
  ])("falls back for %s", (hash) => {
    expect(nativeAdminPage(hash, true)).toBe("status")
  })
  it.each(["network", "diagnostics", "datalogger"])(
    "does not expose local-only %s on HTTPS",
    (page) => {
      expect(nativeAdminPage("#" + page, false)).toBe("status")
    }
  )
  it.each(["input", "output", "processing", "safety", "validation"])(
    "keeps historical protected %s navigation",
    (page) => {
      expect(nativeAdminPage("#" + page, false)).toBe(page)
    }
  )
})
