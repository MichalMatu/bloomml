import { useEffect, useState } from "react"
import { createDefaultIpoProfile } from "@/domain/ipo-profile"
import { emptyNativeInputDraft } from "@/domain/native-ble-sensors"
import { readSavedConfiguration } from "@/domain/native-saved-configuration"

function defaults() {
  return emptyNativeInputDraft(createDefaultIpoProfile())
}

export function useIpoDraft(native: boolean) {
  const [profile, setProfile] = useState(defaults)
  const [savedDraft, setSavedDraft] = useState<string | null>(null)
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
          setSavedDraft(JSON.stringify(saved.profile))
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
    dirty: savedDraft !== JSON.stringify(profile),
    configurationProblem: problem,
    configurationSaved: (value: number, draft: string) => {
      setSavedDraft(draft)
      setGeneration(value)
    },
    reloadConfiguration: () => {
      setGeneration(null)
      setSavedDraft(null)
      setProblem(false)
      setAttempt((previous) => previous + 1)
    },
  }
}
