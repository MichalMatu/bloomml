import { useState } from "react"
import { AppFormField, AppStack, AppStyled } from "@/components/app-chrome"
import { Input } from "@/components/ui/input"
import type { Device } from "@/domain/ipo-profile"
import { availableRfPresets } from "@/domain/native-rf-presets"
import {
  encodeShellyAddress,
  parseShellyAddress,
} from "@/domain/native-output-address"
import { SensorSelect } from "./sensor-select"

type Props = {
  id: string
  device?: Device
  devices: readonly Device[]
  locator: string
  change: (locator: string) => void
}

export function RfAddressFields({ device, devices, locator, change }: Props) {
  const presets = availableRfPresets(devices, device?.id)
  return (
    <SensorSelect
      label="RF433 socket"
      value={locator}
      options={presets.map((p) => ({ value: p.locator, label: p.label }))}
      change={change}
    />
  )
}

export function ShellyAddressFields({ id, locator, change }: Props) {
  const initial = parseShellyAddress(locator)
  const [ip, setIp] = useState(initial?.ip ?? "")
  const [channel, setChannel] = useState(initial?.channel ?? "0")
  const [legacy, setLegacy] = useState(!initial && !!locator)
  return (
    <AppStack gap="sm">
      {legacy && (
        <p role="status">Legacy binding: {locator}. Enter IP to replace it.</p>
      )}
      <AppFormField label="IP address" htmlFor={id + "-ip"}>
        <Input
          id={id + "-ip"}
          value={ip}
          placeholder="192.168.0.10"
          onChange={(e) => {
            setLegacy(false)
            setIp(e.target.value)
            change(encodeShellyAddress(e.target.value, channel))
          }}
        />
      </AppFormField>
      <AppStyled as="p" layout="textSmFontMedium">
        Channel
      </AppStyled>
      <SensorSelect
        label="Shelly channel"
        value={channel}
        options={["0", "1", "2", "3"].map((v) => ({ value: v, label: v }))}
        change={(v) => {
          setLegacy(false)
          setChannel(v)
          change(encodeShellyAddress(ip, v))
        }}
      />
      {!legacy && !locator && ip && (
        <p role="status">Enter a valid private IPv4 address.</p>
      )}
    </AppStack>
  )
}
