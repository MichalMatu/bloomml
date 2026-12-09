import { useEffect, useRef, useState } from "react"
import type { FormEvent } from "react"
import { NetworkStatusCard } from "@/components/native-network/status-card"
import { InternetTimeCard } from "@/components/native-network/internet-time-card"
import { WifiConfigurationCard } from "@/components/native-network/wifi-configuration-card"
import { AccessPointPasswordCard } from "@/components/native-network/access-point-password-card"
import {
  AppPage,
  AppPageHeader,
  AppStyled,
  AppStack,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import {
  readNetworkStatus,
  readNetworkScan,
  requestNetworkScan,
  saveNetworkConfiguration,
  saveApPassword,
  saveInternetTime,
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

  const disabled =
    busy || timeRequested !== null || !status?.configuration_available
  // Retain the last observed control shape during a read outage.
  // Admission still requires fresh configuration_available evidence.
  const apProtected = (status ?? lastStatus)?.ap_protected === true
  const timeSupported = lastStatus?.internet_time_enabled != null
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
          <NetworkStatusCard
            status={status}
            lastStatus={lastStatus}
            refresh={() => setRefresh((n) => n + 1)}
          />
          {timeSupported && (
            <InternetTimeCard
              status={status}
              lastStatus={lastStatus}
              timeRequested={timeRequested}
              timeMessage={timeMessage}
              disabled={disabled}
              changeInternetTime={changeInternetTime}
            />
          )}
        </AppStack>
        <AppStack>
          <WifiConfigurationCard
            status={status}
            lastStatus={lastStatus}
            mode={mode}
            setMode={setMode}
            ssid={ssid}
            setSsid={setSsid}
            selected={selected}
            setSelected={setSelected}
            password={password}
            setPassword={setPassword}
            scan={scan}
            disabled={disabled}
            apProtected={apProtected}
            message={message}
            performScan={performScan}
            save={save}
          />
          <AccessPointPasswordCard
            status={status}
            lastStatus={lastStatus}
            apPassword={apPassword}
            setApPassword={setApPassword}
            apMessage={apMessage}
            disabled={disabled}
            apProtected={apProtected}
            changeApPassword={changeApPassword}
          />
        </AppStack>
      </AppStyled>
    </AppPage>
  )
}
