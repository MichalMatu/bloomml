import {
  parseShellyAddress,
  SHELLY_CHANNEL_CAPACITY,
} from "./native-output-address"
import { withNativeRequestTimeout } from "./native-request-timeout"
import type { StatusSection } from "./native-status-view"

const unavailable = "Unavailable"
const METER_MAX_AGE_MS = 10000
const fields = [
  ["power_w", "Power", "W"],
  ["voltage_v", "Voltage", "V"],
  ["current_a", "Current", "A"],
  ["energy_wh", "Total energy", "kWh"],
  ["temperature_c", "Temperature", "°C"],
] as const

function record(value: unknown): Record<string, unknown> {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw new Error("Invalid meter data")
  return value as Record<string, unknown>
}

export function projectShellyMeters(
  value: unknown,
  observedAt = performance.now()
): StatusSection[] {
  const root = record(value)
  if (
    root.kind !== "bloomml.shelly-meters" ||
    root.schema_version !== 1 ||
    !Array.isArray(root.channels) ||
    root.channels.length > SHELLY_CHANNEL_CAPACITY
  )
    throw new Error("Invalid meter frame")
  const seen = new Set<string>()
  return root.channels.map((raw, index) => {
    const channel = record(raw)
    if (channel.channel !== index || typeof channel.available !== "boolean")
      throw new Error("Invalid channel")
    const fresh = channel.available
    if (
      fresh &&
      (typeof channel.output !== "boolean" ||
        typeof channel.age_ms !== "number" ||
        !Number.isSafeInteger(channel.age_ms) ||
        channel.age_ms < 0 ||
        channel.age_ms >= METER_MAX_AGE_MS)
    )
      throw new Error("Invalid observation")
    let locator: string | undefined
    if (channel.locator !== undefined) {
      if (
        !fresh ||
        typeof channel.locator !== "string" ||
        !parseShellyAddress(channel.locator) ||
        seen.has(channel.locator)
      )
        throw new Error("Invalid meter binding")
      locator = channel.locator
      seen.add(locator)
    }
    return {
      ...(locator ? { shellyLocator: locator } : {}),
      ...(fresh
        ? { meterValidUntil: observedAt + METER_MAX_AGE_MS - Number(channel.age_ms) }
        : {}),
      title: "Shelly " + (index + 1),
      rows: [
        { label: "Read status", value: fresh ? "Available" : unavailable },
        {
          label: "Relay",
          value: fresh ? (channel.output ? "ON" : "OFF") : unavailable,
        },
        ...fields.map(([key, label, unit]) => {
          const measurement = channel[key]
          if (
            fresh &&
            measurement !== null &&
            (typeof measurement !== "number" || !Number.isFinite(measurement))
          )
            throw new Error("Invalid measurement")
          return {
            label,
            value:
              fresh && typeof measurement === "number"
                ? (key === "energy_wh"
                    ? measurement / 1000
                    : measurement
                  ).toLocaleString("en-GB", {
                    maximumFractionDigits: 3,
                  }) +
                  " " +
                  unit
                : unavailable,
          }
        }),
      ],
    }
  })
}

export function unavailableShellyMeters(
  sections: StatusSection[]
): StatusSection[] {
  return sections.map((section) => ({
    title: section.title,
    rows: section.rows.map((row) => ({ label: row.label, value: unavailable })),
  }))
}

// Read-only presentation expiry. A stale snapshot loses both its values and
// its binding; never turn an old relay observation into a current state.
export function expireShellyMeters(
  sections: StatusSection[],
  now = performance.now()
): StatusSection[] {
  return sections.map((section) =>
    section.meterValidUntil !== undefined && section.meterValidUntil <= now
      ? unavailableShellyMeters([section])[0]
      : section
  )
}

export async function readShellyMeters(
  signal: AbortSignal,
  requested = ""
): Promise<StatusSection[]> {
  // Conservatively include time spent fetching and decoding the response.
  const observedAt = performance.now()
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/shelly", {
        method: "GET",
        cache: "no-store",
        credentials: "omit",
        redirect: "error",
        signal: requestSignal,
        headers: {
          Accept: "application/json",
          ...(requested ? { "X-BloomML-Shelly-Locators": requested } : {}),
        },
      })
      if (
        !response.ok ||
        !response.headers.get("content-type")?.includes("application/json")
      )
        throw new Error("Meters unavailable")
      const rows = projectShellyMeters(await response.json(), observedAt)
      const wanted = requested.split(",")
      if (
        rows.some((r) => r.shellyLocator && !wanted.includes(r.shellyLocator))
      )
        throw new Error("Unrequested meter binding")
      return rows
    },
    signal
  )
}
