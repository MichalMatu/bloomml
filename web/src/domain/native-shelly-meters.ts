import { withNativeRequestTimeout } from "./native-request-timeout"
import type { StatusSection } from "./native-status-view"

const unavailable = "Niedostępne"
const fields = [
  ["power_w", "Moc", "W"],
  ["voltage_v", "Napięcie", "V"],
  ["current_a", "Prąd", "A"],
  ["energy_wh", "Energia łącznie", "kWh"],
  ["temperature_c", "Temperatura", "°C"],
] as const

function record(value: unknown): Record<string, unknown> {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw new Error("Invalid meter data")
  return value as Record<string, unknown>
}

export function projectShellyMeters(value: unknown): StatusSection[] {
  const root = record(value)
  if (
    root.kind !== "bloomml.shelly-meters" ||
    root.schema_version !== 1 ||
    !Array.isArray(root.channels) ||
    root.channels.length > 6
  )
    throw new Error("Invalid meter frame")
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
        channel.age_ms >= 10000)
    )
      throw new Error("Invalid observation")
    return {
      title: "Shelly " + (index + 1),
      rows: [
        { label: "Stan odczytu", value: fresh ? "Dostępny" : unavailable },
        {
          label: "Przekaźnik",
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
                  ).toLocaleString("pl-PL", {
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

export async function readShellyMeters(
  signal: AbortSignal
): Promise<StatusSection[]> {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/shelly", {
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
        throw new Error("Meters unavailable")
      return projectShellyMeters(await response.json())
    },
    signal
  )
}
