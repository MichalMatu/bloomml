import type { IpoProfileV2, Targets } from "./ipo-profile"

export type DraftControl = IpoProfileV2["control"]
export type TargetPeriod = "day" | "night"

export function patchDraftTarget(
  control: DraftControl,
  period: TargetPeriod,
  field: keyof Targets,
  value: number | boolean
): DraftControl {
  return {
    ...control,
    targets: {
      ...control.targets,
      [period]: {
        ...control.targets[period],
        [field]: value,
        ...(field === "co2_enabled" ? { co2_ppm: value ? 900 : 0 } : {}),
      },
    },
  }
}
// One optional input value maps to both existing v2 CO2 fields.
export function patchOptionalCo2Target(
  control: DraftControl,
  period: TargetPeriod,
  value: string
): DraftControl {
  const present = value.trim() !== ""
  return {
    ...control,
    targets: {
      ...control.targets,
      [period]: {
        ...control.targets[period],
        co2_enabled: present,
        co2_ppm: present ? Number(value) : 0,
      },
    },
  }
}

export function displayScheduleHour(hour: number) {
  return Number.isInteger(hour) && hour >= 0 && hour <= 23
    ? String(hour).padStart(2, "0") + ":00"
    : "—"
}
export function targetSummary(control: DraftControl, period: TargetPeriod) {
  const target = control.targets[period]
  return {
    temperature: target.air_temperature_c + "°C",
    humidity:
      control.humidity_mode === "RH"
        ? target.relative_humidity_pct + "% RH"
        : target.air_vpd_kpa + " kPa",
    co2: target.co2_enabled
      ? (target.co2_ppm ?? "—") + " ppm"
      : "CO₂ target off",
    starts: displayScheduleHour(
      period === "day"
        ? control.schedule.day_start_hour
        : control.schedule.night_start_hour
    ),
  }
}
