import { AppSelectTrigger } from "@/components/app-chrome"
import {
  Select,
  SelectContent,
  SelectItem,
  SelectValue,
} from "@/components/ui/select"
export function SensorSelect({
  label,
  value,
  options,
  change,
  disabled = false,
}: {
  label: string
  value: string
  options: readonly { value: string; label: string }[]
  change: (value: string) => void
  disabled?: boolean
}) {
  return (
    <Select
      value={value || undefined}
      onValueChange={change}
      disabled={disabled}
    >
      <AppSelectTrigger aria-label={label}>
        <SelectValue placeholder={label} />
      </AppSelectTrigger>
      <SelectContent>
        {options.map((o) => (
          <SelectItem key={o.value} value={o.value}>
            {o.label}
          </SelectItem>
        ))}
      </SelectContent>
    </Select>
  )
}
