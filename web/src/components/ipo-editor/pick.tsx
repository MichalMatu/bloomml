import { AppFormField, AppSelectTrigger } from "@/components/app-chrome"
import {
  Select,
  SelectContent,
  SelectItem,
  SelectValue,
} from "@/components/ui/select"

export function Pick({
  id,
  label,
  value,
  options,
  onChange,
}: {
  id: string
  label: string
  value: string
  options: readonly { value: string; label: string }[]
  onChange: (value: string) => void
}) {
  return (
    <AppFormField label={label} htmlFor={id}>
      <Select value={value || undefined} onValueChange={onChange}>
        <AppSelectTrigger id={id}>
          <SelectValue placeholder="Wybierz" />
        </AppSelectTrigger>
        <SelectContent>
          {options.map((o) => (
            <SelectItem key={o.value} value={o.value}>
              {o.label}
            </SelectItem>
          ))}
        </SelectContent>
      </Select>
    </AppFormField>
  )
}
