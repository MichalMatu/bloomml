import {
  AppActionRow,
  AppCardBody,
  AppFormField,
  AppMutedText,
  AppSelectTrigger,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardContent,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import type { FormEvent } from "react"
import { Input } from "@/components/ui/input"
import {
  Select,
  SelectContent,
  SelectItem,
  SelectValue,
} from "@/components/ui/select"
import { isWifiMode } from "@/domain/native-network"
import type {
  NetworkStatus,
  NetworkScan,
  WifiMode,
} from "@/domain/native-network"

export function WifiConfigurationCard({
  status,
  lastStatus,
  mode,
  setMode,
  ssid,
  setSsid,
  selected,
  setSelected,
  password,
  setPassword,
  scan,
  disabled,
  apProtected,
  message,
  performScan,
  save,
}: {
  status: NetworkStatus | null
  lastStatus: NetworkStatus | null
  mode: WifiMode
  setMode: (value: WifiMode) => void
  ssid: string
  setSsid: (value: string) => void
  selected: string
  setSelected: (value: string) => void
  password: string
  setPassword: (value: string) => void
  scan: NetworkScan | null
  disabled: boolean
  apProtected: boolean
  message: string
  performScan: () => Promise<void>
  save: (event: FormEvent) => Promise<void>
}) {
  const selectedNetwork = scan?.networks.find(
    (item) => item.ssid_hex === selected
  )
  const selectionUnavailable =
    mode !== "ap" && selected !== "manual" && !selectedNetwork?.supported
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>Wi-Fi configuration</CardTitle>
        <CardDescription>
          Configure Wi-Fi over the local network. The BloomML access point
          remains available for recovery.
        </CardDescription>
      </CardHeader>
      <CardContent>
        {(status ?? lastStatus)?.setup_access ? (
          <form onSubmit={save} autoComplete="off">
            <AppCardBody>
              <AppFormField label="Wi-Fi mode" htmlFor="wifi-mode">
                <Select
                  value={mode}
                  disabled={disabled}
                  onValueChange={(value) => {
                    if (isWifiMode(value)) setMode(value)
                  }}
                >
                  <AppSelectTrigger id="wifi-mode">
                    <SelectValue />
                  </AppSelectTrigger>
                  <SelectContent>
                    <SelectItem value="ap">AP — local network only</SelectItem>
                    <SelectItem value="sta">STA — home network</SelectItem>
                    <SelectItem value="ap_sta">
                      AP + STA — both networks
                    </SelectItem>
                  </SelectContent>
                </Select>
              </AppFormField>
              {mode !== "ap" && !apProtected && (
                <AppMutedText>
                  An open AP does not encrypt Wi-Fi traffic. Use a protected AP
                  if you want to keep home Wi-Fi credentials private.
                </AppMutedText>
              )}
              {mode !== "ap" && (
                <>
                  <AppActionRow>
                    <Button
                      type="button"
                      variant="outline"
                      disabled={disabled}
                      onClick={() => void performScan()}
                    >
                      Scan networks
                    </Button>
                  </AppActionRow>
                  <AppMutedText>
                    {scan?.state === "pending"
                      ? "Scanning…"
                      : scan?.state === "failed"
                        ? "Scan failed. Enter SSID manually or retry."
                        : scan?.state === "ready"
                          ? "Select a compatible network or enter SSID manually."
                          : "Scan or enter SSID manually."}
                  </AppMutedText>
                  <AppFormField label="Network" htmlFor="wifi-network">
                    <Select
                      value={selected}
                      disabled={disabled}
                      onValueChange={setSelected}
                    >
                      <AppSelectTrigger id="wifi-network">
                        <SelectValue />
                      </AppSelectTrigger>
                      <SelectContent>
                        <SelectItem value="manual">
                          Enter SSID manually
                        </SelectItem>
                        {selected !== "manual" && !selectedNetwork && (
                          <SelectItem value={selected} disabled>
                            Previously selected network unavailable
                          </SelectItem>
                        )}
                        {(scan?.networks ?? []).map((item) => (
                          <SelectItem
                            key={item.ssid_hex}
                            value={item.ssid_hex}
                            disabled={!item.supported}
                          >
                            {item.ssid} · {item.rssi} dBm
                            {item.supported ? "" : " · unsupported"}
                          </SelectItem>
                        ))}
                      </SelectContent>
                    </Select>
                  </AppFormField>
                  {selectionUnavailable && (
                    <AppMutedText>
                      Selected network is no longer available. Scan again or
                      enter SSID manually.
                    </AppMutedText>
                  )}
                  {selected === "manual" && (
                    <AppFormField label="SSID" htmlFor="wifi-ssid">
                      <Input
                        id="wifi-ssid"
                        value={ssid}
                        disabled={disabled}
                        onChange={(event) => setSsid(event.target.value)}
                        required
                        autoComplete="off"
                      />
                    </AppFormField>
                  )}
                  <AppFormField label="Wi-Fi password" htmlFor="wifi-password">
                    <Input
                      id="wifi-password"
                      type="password"
                      value={password}
                      disabled={disabled}
                      onChange={(event) => setPassword(event.target.value)}
                      required
                      autoComplete="new-password"
                    />
                  </AppFormField>
                </>
              )}
              <AppMutedText>
                STA mode disconnects the setup AP after the home network is
                confirmed. The AP returns if the home network becomes
                unavailable.
              </AppMutedText>
              <AppActionRow>
                <Button
                  type="submit"
                  disabled={disabled || selectionUnavailable}
                >
                  Save &amp; Connect
                </Button>
              </AppActionRow>
              <div role="status" aria-live="polite">
                {status?.operation === "pending"
                  ? "Network setting change pending. Wait for device confirmation."
                  : status?.operation === "saved"
                    ? "Network setting change confirmed by the controller."
                    : status?.operation === "failed"
                      ? "Network setting change failed. Check the current device state before retrying."
                      : message}
              </div>
            </AppCardBody>
          </form>
        ) : (
          <AppMutedText>
            Network changes are available only from the device AP.
          </AppMutedText>
        )}
      </CardContent>
    </Card>
  )
}
