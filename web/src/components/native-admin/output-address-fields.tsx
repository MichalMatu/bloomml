import { useState } from "react"
import { AppFormField, AppStack, AppStyled } from "@/components/app-chrome"
import { Input } from "@/components/ui/input"
import type { Device } from "@/domain/ipo-profile"
import { availableRfPresets, RF_PRESETS } from "@/domain/native-rf-presets"
import {
  emptyRfAddress,
  encodeRfAddress,
  parseRfAddress,
  encodeShellyAddress,
  parseShellyAddress,
  rfAddressesOverlap,
} from "@/domain/native-output-address"
import type { RfAddress } from "@/domain/native-output-address"
import { SensorSelect } from "./sensor-select"

type Props = {
  id: string
  device?: Device
  devices: readonly Device[]
  locator: string
  change: (locator: string) => void
}

export function RfAddressFields({
  id,
  device,
  devices,
  locator,
  change,
}: Props) {
  const initial = parseRfAddress(locator)
  const [custom, setCustom] = useState(!!initial)
  const [frame, setFrame] = useState<RfAddress>(initial ?? emptyRfAddress)
  const preset = RF_PRESETS.find((p) => p.locator === locator)
  const presets = availableRfPresets(devices, device?.id).filter(
    (p) =>
      !devices.some(
        (d) =>
          d.id !== device?.id &&
          d.driver === "rf433.binary_socket" &&
          rfAddressesOverlap(d.locator, p.locator)
      )
  )
  const fields: [keyof RfAddress, string][] = [
    ["on", "ON code"],
    ["off", "OFF code"],
    ["protocol", "Protocol"],
    ["bits", "Bit length"],
    ["pulseUs", "Pulse length (µs)"],
    ["repeat", "Repeat"],
  ]
  function update(key: keyof RfAddress, value: string) {
    const next = { ...frame, [key]: value }
    setFrame(next)
    change(encodeRfAddress(next))
  }
  return (
    <AppStack gap="sm">
      <AppStyled as="p" layout="textSmFontMedium">
        RF433 profile
      </AppStyled>
      <SensorSelect
        label="RF433 profile"
        value={custom ? "custom" : locator}
        options={[
          ...presets.map((p) => ({ value: p.locator, label: p.label })),
          ...(device &&
          !parseRfAddress(device.locator) &&
          !RF_PRESETS.some((p) => p.locator === device.locator)
            ? [{ value: device.locator, label: device.locator + " · legacy" }]
            : []),
          { value: "custom", label: "Custom" },
        ]}
        change={(v) => {
          setCustom(v === "custom")
          change(v === "custom" ? encodeRfAddress(frame) : v)
        }}
      />
      {(preset || custom) && (
        <AppStyled layout="gridGap3SmGridCols2">
          {fields.map(([key, label]) => (
            <AppFormField key={key} label={label} htmlFor={id + "-rf-" + key}>
              <Input
                id={id + "-rf-" + key}
                value={custom ? frame[key] : String(preset?.[key] ?? "")}
                readOnly={!custom}
                inputMode="numeric"
                onChange={(e) => update(key, e.target.value)}
              />
            </AppFormField>
          ))}
        </AppStyled>
      )}
      {custom && !locator && (
        <p role="status">
          Enter valid, distinct ON and OFF codes and frame parameters.
        </p>
      )}
    </AppStack>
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
