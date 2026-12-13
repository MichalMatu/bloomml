import { validateIpoProfile, MAX_IPO_IMPORT_FILE_BYTES } from "./ipo-profile"
import type { IpoProfileV2 } from "./ipo-profile"

export const DRAFT_STORAGE_KEY = "bloomml.native.ipo-draft.v1"
type StoragePort = Pick<Storage, "getItem" | "setItem">
export type DraftStorageState =
  | {
      kind: "empty" | "saved" | "invalid"
      raw: string | null
      profile: IpoProfileV2 | null
    }
  | { kind: "unavailable"; raw: null; profile: null }
export type DraftWriteResult =
  | { kind: "saved"; raw: string }
  | { kind: "invalid_draft" | "invalid_storage" | "conflict" | "unavailable" }

export function readStoredDraft(
  storage: StoragePort | null
): DraftStorageState {
  if (!storage) return { kind: "unavailable", raw: null, profile: null }
  let raw: string | null
  try {
    raw = storage.getItem(DRAFT_STORAGE_KEY)
  } catch {
    return { kind: "unavailable", raw: null, profile: null }
  }
  if (raw === null) return { kind: "empty", raw, profile: null }
  const invalid = { kind: "invalid" as const, raw, profile: null }
  if (
    raw.length > MAX_IPO_IMPORT_FILE_BYTES ||
    new TextEncoder().encode(raw).length > MAX_IPO_IMPORT_FILE_BYTES
  )
    return invalid
  try {
    const envelope: unknown = JSON.parse(raw)
    if (!envelope || typeof envelope !== "object" || Array.isArray(envelope))
      return invalid
    const object = envelope as Record<string, unknown>
    if (
      Object.keys(object).length !== 2 ||
      object.version !== 1 ||
      !Object.hasOwn(object, "profile")
    )
      return invalid
    if (validateIpoProfile(object.profile, { allowEmptyDevices: true }).length)
      return invalid
    return { kind: "saved", raw, profile: object.profile as IpoProfileV2 }
  } catch {
    return invalid
  }
}

// The read-before-write guard detects an already changed snapshot, not an
// atomic cross-tab lock. Invalid stored data is preserved until explicit reset.
export function writeStoredDraft(
  storage: StoragePort | null,
  baseline: DraftStorageState,
  profile: IpoProfileV2,
  replaceInvalid = false
): DraftWriteResult {
  if (!storage || baseline.kind === "unavailable")
    return { kind: "unavailable" }
  if (baseline.kind === "invalid" && !replaceInvalid)
    return { kind: "invalid_storage" }
  try {
    if (validateIpoProfile(profile, { allowEmptyDevices: true }).length)
      return { kind: "invalid_draft" }
    const raw = JSON.stringify({ version: 1, profile })
    if (new TextEncoder().encode(raw).length > MAX_IPO_IMPORT_FILE_BYTES)
      return { kind: "invalid_draft" }
    if (storage.getItem(DRAFT_STORAGE_KEY) !== baseline.raw)
      return { kind: "conflict" }
    storage.setItem(DRAFT_STORAGE_KEY, raw)
    if (storage.getItem(DRAFT_STORAGE_KEY) !== raw) return { kind: "conflict" }
    return { kind: "saved", raw }
  } catch {
    return { kind: "unavailable" }
  }
}
