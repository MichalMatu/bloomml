import type { ProcessKind } from "./ipo-catalog"
import type { DraftControl } from "./ipo-control-draft"
import { targetSummary } from "./ipo-control-draft"
import { dashboardSummary } from "./native-overview"
import type { StatusSection } from "./native-status-view"

export function processCardSummary(
  kind: ProcessKind,
  control: DraftControl,
  sections: readonly StatusSection[]
) {
  // Sections are current validated controller observations. The draft's source
  // assignments do not determine their physical identity or applied targets.
  const values = dashboardSummary(sections, true)
  const day = targetSummary(control, "day")
  const night = targetSummary(control, "night")
  switch (kind) {
    case "temperature":
      return {
        reading: values.temperature,
        label: "Controller temperature",
        target:
          "Draft targets · " + day.temperature + " / " + night.temperature,
      }
    case "humidity":
      return {
        reading: values.humidity,
        label: "Controller humidity",
        target: "Draft targets · " + day.humidity + " / " + night.humidity,
      }
    case "light_schedule":
      return {
        reading: values.clock,
        label: "Controller clock",
        target: "Draft schedule · " + day.starts + "–" + night.starts,
      }
    case "co2_safety":
      return { reading: values.co2, label: "Controller CO₂", target: "" }
    case "co2_target":
      return {
        reading: values.co2,
        label: "Controller CO₂",
        target: "Draft targets · " + day.co2 + " / " + night.co2,
      }
    default:
      return { reading: "—", label: "Live data unavailable", target: "" }
  }
}
