import type { NativeStatusEvidence } from "./native-status-view"

export type OnboardReading = {
  main: string
  secondary: string
  metaLeft: string
  metaRight: string
}
export type OnboardReadings = { co2: OnboardReading; clock: OnboardReading }

export function formatInputAge(ms: number): string {
  const seconds = Math.floor(ms / 1000)
  return seconds < 60
    ? seconds + "s ago"
    : seconds < 3600
      ? Math.floor(seconds / 60) + "m ago"
      : Math.floor(seconds / 3600) + "h ago"
}

const timeFormat = new Intl.DateTimeFormat("en-GB", {
  timeZone: "Europe/Warsaw",
  hour: "2-digit",
  minute: "2-digit",
  second: "2-digit",
  hourCycle: "h23",
})
const dateFormat = new Intl.DateTimeFormat("en-GB", {
  timeZone: "Europe/Warsaw",
  day: "2-digit",
  month: "short",
})
const clockText = (seconds: number) =>
  timeFormat.format(new Date(seconds * 1000))

// The compiled Mint reference is the only qualified physical mapping.
// Semantic T/RH measurements are NOT SCD41 observations. Never copy them.
export function projectOnboardReadings(
  evidence: NativeStatusEvidence | null
): OnboardReadings {
  const co2 =
    evidence?.health.profile?.active_origin === "builtin_mint"
      ? evidence.cycle.input?.measurements.co2_ppm
      : undefined
  const valid = co2?.status === "fresh" || co2?.status === "stale"
  const co2Reading: OnboardReading = {
    main:
      co2?.status === "fresh" &&
      co2.value !== null &&
      Number.isFinite(co2.value)
        ? co2.value.toLocaleString("en-GB", {
            maximumFractionDigits: 0,
            useGrouping: false,
          }) + " ppm"
        : "—",
    secondary: "CO₂",
    metaLeft:
      co2?.status === "stale"
        ? "Stale"
        : co2?.status === "invalid"
          ? "Invalid"
          : "",
    metaRight:
      valid && co2.age_ms !== null
        ? "Last valid " + formatInputAge(co2.age_ms)
        : "Last valid —",
  }
  const clock = evidence?.local_clock
  const clockValid =
    clock?.valid === true &&
    clock.unix_time_s !== null &&
    Number.isFinite(clock.unix_time_s)
  const time = clockValid ? clock.unix_time_s : null
  const sync = clock?.last_ntp_sync_unix_s
  return {
    co2: co2Reading,
    clock: {
      main: time !== null ? clockText(time) : "—",
      secondary:
        time !== null ? dateFormat.format(new Date(time * 1000)) : "Clock",
      metaLeft:
        sync != null && Number.isFinite(sync) ? "NTP " + clockText(sync) : "",
      metaRight: clockValid
        ? "Valid"
        : clock?.valid === false
          ? "Invalid"
          : "Unavailable",
    },
  }
}
