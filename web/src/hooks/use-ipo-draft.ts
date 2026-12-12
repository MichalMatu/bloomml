import { useState, useRef } from "react"
import type { SetStateAction } from "react"
import { createDefaultIpoProfile } from "@/domain/ipo-profile"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { emptyNativeInputDraft } from "@/domain/native-ble-sensors"
import { readStoredDraft, writeStoredDraft } from "@/domain/ipo-draft-storage"
import type { DraftStorageState } from "@/domain/ipo-draft-storage"

function browserStorage(): Storage | null {
  try {
    return window.localStorage
  } catch {
    return null
  }
}
function defaults(native: boolean) {
  const profile = createDefaultIpoProfile()
  return native ? emptyNativeInputDraft(profile) : profile
}
const labels = {
  empty: "Not saved yet",
  saved: "Saved in this browser",
  invalid: "Stored draft unreadable · reset to replace",
  unavailable: "Browser storage unavailable",
  invalid_draft: "Unsaved changes · fix draft errors",
  invalid_storage: "Stored draft unreadable · reset to replace",
  conflict: "Draft changed in another tab · reload before editing",
} as const
export function useIpoDraft(native: boolean) {
  const [initial] = useState(() => {
    const baseline = readStoredDraft(native ? browserStorage() : null)
    return { baseline, profile: baseline.profile ?? defaults(native) }
  })
  const [profile, setView] = useState(initial.profile)
  const current = useRef(initial.profile)
  const baseline = useRef<DraftStorageState>(initial.baseline)
  const [storageLabel, setStorageLabel] = useState<string>(
    labels[initial.baseline.kind]
  )
  // Called from user events only: no I/O in React state updater or render.
  function commit(
    update: SetStateAction<IpoProfileV2>,
    replaceInvalid = false
  ) {
    const next = typeof update === "function" ? update(current.current) : update
    if (next === current.current && !replaceInvalid) return
    current.current = next
    setView(next)
    if (!native) return
    const result = writeStoredDraft(
      browserStorage(),
      baseline.current,
      next,
      replaceInvalid
    )
    if (result.kind === "saved")
      baseline.current = { kind: "saved", raw: result.raw, profile: next }
    setStorageLabel(labels[result.kind])
  }
  return {
    profile,
    setProfile: commit,
    reset: () => commit(defaults(native), true),
    storageLabel: native ? storageLabel : undefined,
  }
}
