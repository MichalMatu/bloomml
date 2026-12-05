import { withNativeRequestTimeout } from "./native-request-timeout"
import { projectNativeStatus } from "./native-status-view"
import type { NativeStatusEvidence, StatusSection } from "./native-status-view"

export function decodeLocalStatus(value: unknown): StatusSection[] {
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
  // The projection reads a presentation subset; a malformed nested field
  // throws and clears the displayed frame instead of retaining old evidence.
  const evidence = value as unknown as NativeStatusEvidence
  if (!evidence.cycle || !evidence.supervisor || !evidence.health?.wifi)
    throw new Error("Incomplete controller status")
  return projectNativeStatus(evidence)
}

export async function readLocalStatus(
  signal: AbortSignal
): Promise<StatusSection[]> {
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
      return decodeLocalStatus(await response.json())
    },
    signal
  )
}
