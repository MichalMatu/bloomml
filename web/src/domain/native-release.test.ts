import { describe, expect, it } from "vitest"
import { decodeNativeRelease, releaseSection } from "./native-release"

const release = {
  firmware_git_sha: "a".repeat(40),
  frontend_source_sha256: "b".repeat(64),
  package_sha256: "c".repeat(64),
}

describe("native release identity", () => {
  it("validates exact identities and compares the full frontend fingerprint", () => {
    expect(decodeNativeRelease(release)).toEqual(release)
    expect(
      releaseSection(release.frontend_source_sha256, release).rows.at(-1)?.value
    ).toBe("Match")
    expect(
      releaseSection("b".repeat(63) + "d", release).rows.at(-1)?.value
    ).toBe("Mismatch")
    expect(releaseSection(null, release).rows.at(-1)?.value).toBe("Unverified")
    expect(
      releaseSection(release.frontend_source_sha256, null).rows.at(-1)?.value
    ).toBe("Unverified")
  })
  it.each([
    null,
    {},
    { ...release, firmware_git_sha: "unknown" },
    { ...release, package_sha256: "short" },
    { ...release, frontend_source_sha256: "x".repeat(64) },
  ])("rejects malformed or legacy identity", (value) => {
    expect(() => decodeNativeRelease(value)).toThrow()
  })
})
