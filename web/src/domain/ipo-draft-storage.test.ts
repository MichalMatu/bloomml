import { describe, it, expect } from "vitest"
import { createDefaultIpoProfile, parseIpoJson } from "./ipo-profile"
import { emptyNativeInputDraft } from "./native-ble-sensors"
import {
  DRAFT_STORAGE_KEY,
  readStoredDraft,
  writeStoredDraft,
} from "./ipo-draft-storage"

function memory(initial: string | null = null) {
  let raw = initial
  return {
    getItem: (key: string) => {
      expect(key).toBe(DRAFT_STORAGE_KEY)
      return raw
    },
    setItem: (key: string, value: string) => {
      expect(key).toBe(DRAFT_STORAGE_KEY)
      raw = value
    },
  }
}
describe("browser-local draft storage", () => {
  it("restores a valid native draft across reload without changing deployment status", () => {
    const storage = memory(),
      profile = emptyNativeInputDraft(createDefaultIpoProfile())
    expect(readStoredDraft(storage).kind).toBe("empty")
    const result = writeStoredDraft(storage, readStoredDraft(storage), profile)
    expect(result.kind).toBe("saved")
    expect(readStoredDraft(storage)).toMatchObject({ kind: "saved", profile })
    expect(readStoredDraft(storage).profile?.deployment_status).toBe(
      "draft_not_applied"
    )
  })
  it("never overwrites corrupt, unknown-version or applied profiles during ordinary edits", () => {
    const p = createDefaultIpoProfile()
    for (const raw of [
      "{",
      JSON.stringify({ version: 2, profile: p }),
      JSON.stringify({
        version: 1,
        profile: { ...p, deployment_status: "active" },
      }),
      "x".repeat(132000),
    ]) {
      const storage = memory(raw),
        baseline = readStoredDraft(storage)
      expect(baseline.kind).toBe("invalid")
      expect(writeStoredDraft(storage, baseline, p).kind).toBe(
        "invalid_storage"
      )
      expect(storage.getItem(DRAFT_STORAGE_KEY)).toBe(raw)
      expect(writeStoredDraft(storage, baseline, p, true).kind).toBe("saved")
    }
  })
  it("preserves the last valid snapshot during invalid edits", () => {
    const storage = memory(),
      p = createDefaultIpoProfile()
    expect(writeStoredDraft(storage, readStoredDraft(storage), p).kind).toBe(
      "saved"
    )
    const baseline = readStoredDraft(storage)
    expect(
      writeStoredDraft(storage, baseline, { ...p, profile_id: "" }).kind
    ).toBe("invalid_draft")
    expect(readStoredDraft(storage)).toEqual(baseline)
  })
  it("detects an intervening write by a different editor", () => {
    const storage = memory(),
      p = createDefaultIpoProfile(),
      baseline = readStoredDraft(storage)
    expect(writeStoredDraft(storage, baseline, p).kind).toBe("saved")
    expect(
      writeStoredDraft(storage, baseline, { ...p, profile_id: "other" }).kind
    ).toBe("conflict")
    expect(readStoredDraft(storage).profile).toEqual(p)
  })
  it("reports blocked or failing storage without throwing", () => {
    const p = createDefaultIpoProfile()
    expect(readStoredDraft(null).kind).toBe("unavailable")
    const storage = {
      getItem: () => null,
      setItem: () => {
        throw Error("quota")
      },
    }
    expect(writeStoredDraft(storage, readStoredDraft(storage), p).kind).toBe(
      "unavailable"
    )
    expect(
      readStoredDraft({
        getItem: () => {
          throw Error("denied")
        },
        setItem: () => {},
      }).kind
    ).toBe("unavailable")
  })
})

describe("native empty equipment draft", () => {
  it("preserves targets before equipment, without widening the strict import contract", () => {
    const p = emptyNativeInputDraft(createDefaultIpoProfile())
    p.control.targets.day.air_temperature_c = 25
    const storage = memory()
    expect(writeStoredDraft(storage, readStoredDraft(storage), p).kind).toBe(
      "saved"
    )
    expect(readStoredDraft(storage).profile).toEqual(p)
    expect(parseIpoJson(JSON.stringify(p)).success).toBe(false)
    expect(
      parseIpoJson(JSON.stringify(p), { allowEmptyDevices: true })
    ).toMatchObject({ success: true, profile: p })
    expect(
      writeStoredDraft(storage, readStoredDraft(storage), {
        ...p,
        deployment_status: "active",
      } as unknown as typeof p).kind
    ).toBe("invalid_draft")
  })
})
