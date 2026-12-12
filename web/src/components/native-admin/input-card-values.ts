import type { BleSensor } from "@/domain/native-ble-sensors"
export const inputPriorities = [
  { value: "0", label: "Primary" },
  { value: "1", label: "Backup 1" },
  { value: "2", label: "Backup 2" },
  { value: "3", label: "Backup 3" },
]
export const reading = (
  sensor: BleSensor | undefined,
  field: "temperature" | "humidity",
  unit: string
) =>
  sensor && sensor.age !== null && sensor.age < 30000 && sensor[field] !== null
    ? sensor[field].toLocaleString("en-GB", { maximumFractionDigits: 1 }) + unit
    : "—"
