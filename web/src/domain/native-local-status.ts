import { withNativeRequestTimeout } from "./native-request-timeout"
import { readShellyMeters } from "./native-shelly-meters"
import { projectNativeStatus } from "./native-status-view"
import type { NativeStatusEvidence, StatusSection } from "./native-status-view"
import { assertNativeStatusEvidence } from "./native-status-evidence"

export function decodeLocalStatusEvidence(
  value: unknown
): NativeStatusEvidence {
  if (
    !value ||
    typeof value !== "object" ||
    !("kind" in value) ||
    value.kind !== "bloomml.native-status" ||
    !("schema_version" in value) ||
    value.schema_version !== 1 ||
    !("generation" in value) ||
    typeof value.generation !== "number" ||
    !Number.isSafeInteger(value.generation) ||
    value.generation <= 0
  )
    throw new Error("Invalid controller status")
  assertNativeStatusEvidence(value)
  return value
}
export function decodeLocalStatus(value: unknown): StatusSection[] {
  return projectNativeStatus(decodeLocalStatusEvidence(value))
}

export async function readLocalStatusEvidence(
  signal: AbortSignal
): Promise<NativeStatusEvidence> {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/status", {
        method: "GET",
        cache: "no-store",
        credentials: "omit",
        redirect: "error",
        signal: requestSignal,
        headers: { Accept: "application/json" },
      })
      if (
        !response.ok ||
        !response.headers.get("content-type")?.includes("application/json")
      )
        throw new Error("Controller unavailable")
      return decodeLocalStatusEvidence(await response.json())
    },
    signal
  )
}

export async function readLocalStatus(
  signal: AbortSignal
): Promise<StatusSection[]> {
  return projectNativeStatus(await readLocalStatusEvidence(signal))
}

// One read-only observation cycle: never overlap the two requests or
// continue polling meters after the status transport has failed.
export async function readLocalObservation(
  signal: AbortSignal,
  onStatus: (rows: StatusSection[] | null) => void,
  onMeters: (rows: StatusSection[] | null) => void,
  requestedMeters = "",
  onEvidence?: (evidence: NativeStatusEvidence | null) => void
): Promise<void> {
  if (signal.aborted) return
  let status: StatusSection[]
  try {
    const evidence = await readLocalStatusEvidence(signal)
    status = projectNativeStatus(evidence)
    if (!signal.aborted) onEvidence?.(evidence)
  } catch {
    if (!signal.aborted) {
      onEvidence?.(null)
      onStatus(null)
      onMeters(null)
    }
    return
  }
  if (signal.aborted) return
  onStatus(status)
  if (signal.aborted) return
  try {
    const meters = await readShellyMeters(signal, requestedMeters)
    if (!signal.aborted) onMeters(meters)
  } catch {
    if (!signal.aborted) onMeters(null)
  }
}
