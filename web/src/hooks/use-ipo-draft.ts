import { useEffect, useState } from "react"
import { createDefaultIpoProfile } from "@/domain/ipo-profile"
import { emptyNativeInputDraft } from "@/domain/native-ble-sensors"
import { readSavedConfiguration } from "@/domain/native-saved-configuration"
import type { SavedConfiguration } from "@/domain/native-saved-configuration"

function defaults() {
  return emptyNativeInputDraft(createDefaultIpoProfile())
}

export function useIpoDraft(native: boolean) {
  const [profile, setProfile] = useState(defaults)
  const [generation, setGeneration] = useState<number | null>(null)
  const [problem, setProblem] = useState(false)
  const [attempt, setAttempt] = useState(0)

  useEffect(() => {
    if (!native) return
    const controller = new AbortController()
    void (async () => {
      try {
        const saved = await readSavedConfiguration(controller.signal)
        if (!controller.signal.aborted) {
          setProfile(saved.profile)
          setGeneration(saved.generation)
        }
      } catch {
        if (!controller.signal.aborted) setProblem(true)
      }
    })()
    return () => controller.abort()
  }, [native, attempt])

  return {
    profile,
    setProfile,
    reset: () => setProfile(defaults()),
    configurationGeneration: generation,
    configurationProblem: problem,
    configurationSaved: (saved: SavedConfiguration) => {
      setProfile(saved.profile)
      setGeneration(saved.generation)
    },
    reloadConfiguration: () => {
      setGeneration(null)
      setProblem(false)
      setAttempt((previous) => previous + 1)
    },
  }
}
