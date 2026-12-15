import { useEffect, useState } from "react"
import { createDefaultIpoProfile } from "@/domain/ipo-profile"
import { emptyNativeInputDraft } from "@/domain/native-ble-sensors"
import { decodeConfirmedSavedConfiguration } from "@/domain/native-saved-configuration"

function defaults() {
  return emptyNativeInputDraft(createDefaultIpoProfile())
}

export function useIpoDraft(native: boolean) {
  const [profile, setProfile] = useState(defaults)
  const [generation, setGeneration] = useState<number | null>(null)
  const [problem, setProblem] = useState(false)
  const [olderRecord, setOlderRecord] = useState(false)
  const [attempt, setAttempt] = useState(0)

  useEffect(() => {
    if (!native) return
    const controller = new AbortController()
    void (async () => {
      try {
        const response = await fetch("/api/v1/configuration", {
          cache: "no-store",
          credentials: "omit",
          redirect: "error",
          signal: AbortSignal.any([
            controller.signal,
            AbortSignal.timeout(6000),
          ]),
        })
        if (
          !response.ok ||
          response.headers.get("content-type") !== "application/octet-stream"
        )
          throw new Error("Configuration unavailable")
        const body = await response.arrayBuffer()
        const saved = decodeConfirmedSavedConfiguration(
          body,
          response.headers.get("X-BloomML-Configuration-Generation")
        )
        if (!controller.signal.aborted) {
          setProfile(saved.profile)
          setGeneration(saved.generation)
          setOlderRecord(saved.olderRecord)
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
    configurationSaved: (value: number) => {
      setGeneration(value)
      setOlderRecord(false)
    },
    reloadConfiguration: () => {
      setGeneration(null)
      setProblem(false)
      setAttempt((previous) => previous + 1)
    },
    storageLabel: olderRecord
      ? "Older configuration format · save to replace"
      : undefined,
  }
}
