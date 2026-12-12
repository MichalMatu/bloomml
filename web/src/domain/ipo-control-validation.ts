import { keys, numberRange, record } from "./ipo-validation-primitives"

export function validateIpoControl(value: unknown): string[] {
  const errors: string[] = []
  const control = keys(
    value,
    "control",
    ["humidity_mode", "sensor_timeout_ms", "schedule", "targets"],
    errors
  )
  if (control) {
    if (control.humidity_mode !== "RH" && control.humidity_mode !== "VPD") {
      errors.push("control.humidity_mode: RH or VPD")
    }
    numberRange(
      control.sensor_timeout_ms,
      "sensor_timeout_ms",
      5000,
      300000,
      errors,
      true
    )
    const schedule = keys(
      control.schedule,
      "control.schedule",
      ["day_start_hour", "night_start_hour"],
      errors
    )
    if (schedule) {
      numberRange(
        schedule.day_start_hour,
        "day_start_hour",
        0,
        23,
        errors,
        true
      )
      numberRange(
        schedule.night_start_hour,
        "night_start_hour",
        0,
        23,
        errors,
        true
      )
      if (schedule.day_start_hour === schedule.night_start_hour)
        errors.push("schedule: day and night must differ")
    }
    const targets = keys(
      control.targets,
      "control.targets",
      ["day", "night"],
      errors
    )
    if (targets) {
      for (const period of ["day", "night"]) {
        const candidate = targets[period]
        const hasCo2 =
          record(candidate) &&
          ("co2_enabled" in candidate || "co2_ppm" in candidate)
        const t = keys(
          candidate,
          "targets." + period,
          [
            "air_temperature_c",
            "relative_humidity_pct",
            "air_vpd_kpa",
            ...(hasCo2 ? ["co2_enabled", "co2_ppm"] : []),
          ],
          errors
        )
        if (t) {
          numberRange(
            t.air_temperature_c,
            period + ".temperature",
            10,
            40,
            errors
          )
          numberRange(
            t.relative_humidity_pct,
            period + ".humidity",
            20,
            90,
            errors
          )
          numberRange(t.air_vpd_kpa, period + ".vpd", 0.2, 3.5, errors)
          if (hasCo2) {
            if (typeof t.co2_enabled !== "boolean")
              errors.push(period + ".co2_enabled: boolean")
            if (t.co2_enabled === true)
              numberRange(t.co2_ppm, period + ".co2_ppm", 400, 1700, errors)
            else if (t.co2_ppm !== 0)
              errors.push(period + ".co2_ppm: 0 when disabled")
          }
        }
      }
    }
  }
  return errors
}
