import { withNativeRequestTimeout } from "./native-request-timeout"
import type { StatusSection } from "./native-status-view"

export type NativeRelease = {
  firmware_git_sha: string
  frontend_source_sha256: string
  package_sha256: string
}
const hex64 = /^[0-9a-f]{64}$/

export function decodeNativeRelease(value: unknown): NativeRelease {
  if (!value || typeof value !== "object") throw new Error("Invalid release")
  const data = value as Record<string, unknown>
  const firmware = data.firmware_git_sha
  const source = data.frontend_source_sha256
  const pkg = data.package_sha256
  if (
    typeof firmware !== "string" ||
    !/^[0-9a-f]{40}$/.test(firmware) ||
    typeof source !== "string" ||
    !hex64.test(source) ||
    typeof pkg !== "string" ||
    !hex64.test(pkg)
  )
    throw new Error("Invalid release")
  return {
    firmware_git_sha: firmware,
    frontend_source_sha256: source,
    package_sha256: pkg,
  }
}

export function releaseSection(
  local: string | null,
  remote: NativeRelease | null
): StatusSection {
  const source = local && hex64.test(local) ? local : null
  const short = (value: string | null | undefined) =>
    value?.slice(0, 12) ?? "Unavailable"
  return {
    title: "Release identity",
    rows: [
      { label: "Firmware", value: short(remote?.firmware_git_sha) },
      { label: "Panel source", value: short(source) },
      { label: "ESP source", value: short(remote?.frontend_source_sha256) },
      { label: "WWW package", value: short(remote?.package_sha256) },
      {
        label: "Source sync",
        value:
          source && remote
            ? source === remote.frontend_source_sha256
              ? "Match"
              : "Mismatch"
            : "Unverified",
      },
    ],
  }
}

export async function readNativeRelease(signal: AbortSignal) {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/release", {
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
        throw new Error("Release unavailable")
      return decodeNativeRelease(await response.json())
    },
    signal
  )
}
