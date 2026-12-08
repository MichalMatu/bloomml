import { useEffect, useRef, useState } from "react"
import type { FormEvent } from "react"
import {
  AppActionRow,
  AppCardBody,
  AppFormField,
  AppMutedText,
  AppPage,
  AppPageHeader,
  AppSelectTrigger,
  AppStyled,
  AppStack,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardContent,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import {
  Select,
  SelectContent,
  SelectItem,
  SelectValue,
} from "@/components/ui/select"
import {
  isWifiMode,
  readNetworkStatus,
  readNetworkScan,
  requestNetworkScan,
  saveNetworkConfiguration,
  saveApPassword,
  saveInternetTime,
  wifiModeLabels,
} from "@/domain/native-network"
import type {
  NetworkStatus,
  NetworkScan,
  WifiMode,
} from "@/domain/native-network"

export function NativeNetworkPage() {
  const [status, setStatus] = useState<NetworkStatus | null>(null)
  const [lastStatus, setLastStatus] = useState<NetworkStatus | null>(null)
  const [scan, setScan] = useState<NetworkScan | null>(null)
  const [mode, setMode] = useState<WifiMode>("ap_sta")
  const [ssid, setSsid] = useState("")
  const [selected, setSelected] = useState("manual")
  const [password, setPassword] = useState("")
  const [apPassword, setApPassword] = useState("")
  const [apMessage, setApMessage] = useState("")
  const [timeMessage, setTimeMessage] = useState("")
  const [timeRequested, setTimeRequested] = useState<boolean | null>(null)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const initialized = useRef(false)
  const pollController = useRef<AbortController | null>(null)
  const [refresh, setRefresh] = useState(0)
  useEffect(() => {
    const controller = new AbortController()
    pollController.current = controller
    let timer: ReturnType<typeof setTimeout>
    async function poll() {
      try {
        const next = await readNetworkStatus(controller.signal)
        if (controller.signal.aborted) return
        setStatus(next)
        setLastStatus(next)
        setTimeRequested((requested) =>
          requested !== null &&
          (next.operation === "failed" ||
            next.internet_time_enabled === requested)
            ? null
            : requested
        )
        if (!initialized.current) {
          initialized.current = true
          setMode(next.configured_mode)
        }
        if (next.setup_access) {
          try {
            const result = await readNetworkScan(controller.signal)
            if (!controller.signal.aborted) setScan(result)
          } catch {
            if (!controller.signal.aborted) setScan(null)
          }
        } else {
          setScan(null)
        }
      } catch {
        if (!controller.signal.aborted) {
          setStatus(null)
          setScan(null)
        }
      } finally {
        if (!controller.signal.aborted) timer = setTimeout(poll, 1200)
      }
    }
    void poll()
    return () => {
      controller.abort()
      if (pollController.current === controller) pollController.current = null
      clearTimeout(timer)
    }
  }, [refresh])

  async function performScan() {
    if (!status?.configuration_available || busy || timeRequested !== null)
      return
    setBusy(true)
    setMessage("")
    try {
      await requestNetworkScan()
      setScan({ state: "pending", networks: [] })
    } catch {
      setMessage("Scan could not be started. Retry when the setup AP is ready.")
    } finally {
      setBusy(false)
      setRefresh((n) => n + 1)
    }
  }

  async function changeInternetTime(enabled: boolean) {
    if (
      !status?.configuration_available ||
      busy ||
      timeRequested !== null ||
      status.internet_time_enabled === null
    )
      return
    setBusy(true)
    setTimeMessage("")
    // Invalidate pre-submit reads before admitting a new operation. Only
    // a fresh device read after the response can settle this request.
    pollController.current?.abort()
    try {
      await saveInternetTime(enabled)
      setTimeRequested(enabled)
      setStatus(null)
    } catch {
      setTimeMessage(
        "Time setting could not be submitted. Retry when the setup AP is ready."
      )
    } finally {
      setBusy(false)
      setRefresh((n) => n + 1)
    }
  }

  async function changeApPassword(value: string) {
    if (!status?.configuration_available || busy || timeRequested !== null)
      return
    setBusy(true)
    setApMessage("")
    try {
      await saveApPassword(value)
      setApMessage(
        "Change requested. Reconnect to BloomML using the new security settings."
      )
    } catch (error) {
      setApMessage(
        error instanceof Error
          ? error.message
          : "AP settings could not be submitted."
      )
    } finally {
      setApPassword("")
      setBusy(false)
      setRefresh((n) => n + 1)
    }
  }

  async function save(event: FormEvent) {
    event.preventDefault()
    if (!status?.configuration_available || busy || timeRequested !== null)
      return
    if (
      mode !== "ap" &&
      selected !== "manual" &&
      !scan?.networks.some(
        (item) => item.ssid_hex === selected && item.supported
      )
    ) {
      setMessage("Select a current scan result or enter SSID manually.")
      return
    }
    setBusy(true)
    setMessage("")
    try {
      await saveNetworkConfiguration(
        mode,
        ssid,
        password,
        selected === "manual" ? undefined : selected
      )
      setMessage(
        "Connection trial requested. Wait for device confirmation before switching networks."
      )
    } catch (error) {
      setMessage(
        error instanceof Error
          ? error.message
          : "Configuration could not be submitted."
      )
    } finally {
      setPassword("")
      setBusy(false)
      setRefresh((n) => n + 1)
    }
  }

  const rows = [
    [
      "Configured mode",
      status ? wifiModeLabels[status.configured_mode] : "Unavailable",
    ],
    [
      "Active mode",
      status ? wifiModeLabels[status.active_mode] : "Unavailable",
    ],
    ["Station IP", status?.sta_ip ?? "Unavailable"],
    ["Access point IP", status?.ap_ip ?? "Unavailable"],
    [
      "AP security",
      status ? (status.ap_protected ? "WPA2" : "Open") : "Unavailable",
    ],
  ]
  const disabled =
    busy || timeRequested !== null || !status?.configuration_available
  // Retain the last observed control shape during a read outage.
  // Admission still requires fresh configuration_available evidence.
  const apProtected = (status ?? lastStatus)?.ap_protected === true
  const timeSupported = lastStatus?.internet_time_enabled != null
  const timeState = status?.internet_time_enabled ?? null
  const previous = lastStatus?.operation === "saved" ? lastStatus.sta_ip : null
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Network"
        badges={
          <Badge variant="outline">
            {status ? "Connected" : "Unavailable"}
          </Badge>
        }
      />
      <AppStyled layout="gridGap4MdGridCols2">
        <AppStack>
          <Card>
            <CardHeader>
              <CardTitle>Wi-Fi status</CardTitle>
            </CardHeader>
            <CardContent>
              <AppCardBody variant="stack">
                <dl>
                  {rows.map(([label, value]) => (
                    <AppStyled
                      layout="flexItemsCenterJustifyBetweenGap3"
                      key={label}
                    >
                      <dt>{label}</dt>
                      <dd>
                        <AppMutedText>{value}</AppMutedText>
                      </dd>
                    </AppStyled>
                  ))}
                </dl>
                <AppActionRow>
                  <Button
                    variant="outline"
                    type="button"
                    onClick={() => setRefresh((n) => n + 1)}
                  >
                    Refresh
                  </Button>
                </AppActionRow>
                {previous && (
                  <AppMutedText>
                    Last confirmed station address:{" "}
                    <a href={"http://" + previous + "/"}>http://{previous}/</a>
                  </AppMutedText>
                )}
              </AppCardBody>
            </CardContent>
          </Card>
          {timeSupported && (
            <Card>
              <CardHeader>
                <CardTitle>Internet time</CardTitle>
                <CardDescription>
                  Automatic internet sync; RTC remains the clock source.
                </CardDescription>
              </CardHeader>
              <CardContent>
                <AppCardBody variant="stack">
                  <AppStyled layout="flexItemsCenterJustifyBetweenGap3">
                    <span>Automatic synchronization</span>
                    <Badge variant="outline">
                      {timeState === null
                        ? "Unavailable"
                        : timeState
                          ? "Enabled"
                          : "Disabled"}
                    </Badge>
                  </AppStyled>
                  <AppActionRow>
                    <Button
                      type="button"
                      variant="outline"
                      disabled={disabled || timeState === null}
                      onClick={() => {
                        if (timeState !== null)
                          void changeInternetTime(!timeState)
                      }}
                    >
                      {(timeState ?? lastStatus?.internet_time_enabled) === true
                        ? "Disable internet time"
                        : "Enable internet time"}
                    </Button>
                  </AppActionRow>
                  <AppMutedText>
                    {!status
                      ? "Controller unavailable."
                      : !status.setup_access
                        ? "Join the BloomML AP to change this setting."
                        : timeRequested !== null
                          ? "Waiting for device confirmation."
                          : timeMessage ||
                            "Wi-Fi and the local panel remain available."}
                  </AppMutedText>
                </AppCardBody>
              </CardContent>
            </Card>
          )}
        </AppStack>
        <AppStack>
          <Card>
            <CardHeader>
              <CardTitle>Wi-Fi configuration</CardTitle>
              <CardDescription>
                Join the BloomML access point shown on the physical display to
                configure the network.
              </CardDescription>
            </CardHeader>
            <CardContent>
              {status?.setup_access || lastStatus?.setup_access ? (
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
                          <SelectItem value="ap">
                            AP — local network only
                          </SelectItem>
                          <SelectItem value="sta">
                            STA — home network
                          </SelectItem>
                          <SelectItem value="ap_sta">
                            AP + STA — both networks
                          </SelectItem>
                        </SelectContent>
                      </Select>
                    </AppFormField>
                    {mode !== "ap" && !apProtected && (
                      <AppMutedText>
                        An open AP does not encrypt Wi-Fi traffic. Use a
                        protected AP if you want to keep home Wi-Fi credentials
                        private.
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
                        <AppFormField
                          label="Wi-Fi password"
                          htmlFor="wifi-password"
                        >
                          <Input
                            id="wifi-password"
                            type="password"
                            value={password}
                            disabled={disabled}
                            onChange={(event) =>
                              setPassword(event.target.value)
                            }
                            required
                            autoComplete="new-password"
                          />
                        </AppFormField>
                      </>
                    )}
                    <AppMutedText>
                      STA mode disconnects the setup AP after the home network
                      is confirmed. The AP returns if the home network becomes
                      unavailable.
                    </AppMutedText>
                    <AppActionRow>
                      <Button type="submit" disabled={disabled}>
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
          <Card>
            <CardHeader>
              <CardTitle>Access point password</CardTitle>
              <CardDescription>
                Protect the BloomML access point.
              </CardDescription>
            </CardHeader>
            <CardContent>
              {status?.setup_access || lastStatus?.setup_access ? (
                <form
                  autoComplete="off"
                  onSubmit={(event) => {
                    event.preventDefault()
                    if (apPassword) void changeApPassword(apPassword)
                  }}
                >
                  <AppCardBody>
                    <AppFormField label="AP password" htmlFor="ap-password">
                      <Input
                        id="ap-password"
                        type="password"
                        value={apPassword}
                        disabled={disabled}
                        minLength={8}
                        maxLength={63}
                        required
                        autoComplete="new-password"
                        onChange={(event) => setApPassword(event.target.value)}
                      />
                    </AppFormField>
                    <AppMutedText>
                      An open AP is accessible to nearby devices. Set a password
                      if you want to protect it. Changing security disconnects
                      clients.
                    </AppMutedText>
                    <AppActionRow>
                      <Button
                        type="submit"
                        disabled={disabled || apPassword.length < 8}
                      >
                        Save password
                      </Button>
                      {apProtected && (
                        <Button
                          type="button"
                          variant="outline"
                          disabled={disabled}
                          onClick={() => void changeApPassword("")}
                        >
                          Make open
                        </Button>
                      )}
                    </AppActionRow>
                    <div role="status" aria-live="polite">
                      {apMessage}
                    </div>
                  </AppCardBody>
                </form>
              ) : (
                <AppMutedText>
                  Join the BloomML AP to change its password.
                </AppMutedText>
              )}
            </CardContent>
          </Card>
        </AppStack>
      </AppStyled>
    </AppPage>
  )
}
