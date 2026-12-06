import { useEffect, useRef, useState } from "react"

import {
  AppNavigation,
  AppPage,
  AppPageHeader,
  AppStyled,
  AppMutedText,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import {
  LocalRfSocketControls,
  NativeSocketsPage,
} from "@/pages/native-sockets-page"
import { NativeNetworkPage } from "@/pages/native-network-page"
import { useTheme } from "@/components/theme-provider"
import { IpoSetupPage } from "@/pages/ipo-setup-page"
import {
  projectDeviceSections,
  projectNativeStatus,
} from "@/domain/native-status-view"
import { readLocalStatus } from "@/domain/native-local-status"
import {
  readShellyMeters,
  unavailableShellyMeters,
} from "@/domain/native-shelly-meters"
import type { StatusSection } from "@/domain/native-status-view"
import { Input } from "@/components/ui/input"
import { nativeSession, validNativePassword } from "@/domain/native-session"

function NativeStatusCards({ sections }: { sections: StatusSection[] }) {
  return (
    <>
      {sections.map((section) => (
        <Card key={section.title}>
          <CardHeader>
            <CardTitle>{section.title}</CardTitle>
          </CardHeader>
          <CardContent>
            <dl>
              {section.rows.map((field) => (
                <AppStyled
                  layout="flexItemsCenterJustifyBetweenGap3"
                  key={field.label}
                >
                  <dt>{field.label}</dt>
                  <dd>
                    <AppMutedText>{field.value}</AppMutedText>
                  </dd>
                </AppStyled>
              ))}
            </dl>
          </CardContent>
        </Card>
      ))}
    </>
  )
}

function NativeAdminPanel({
  onLogout,
  onSessionExpired,
}: {
  onLogout?: () => void
  onSessionExpired?: () => void
}) {
  const [page, setPage] = useState<"status" | "sockets" | "ipo" | "network">(
    "status"
  )
  const localHttp = window.location.protocol === "http:"
  const observe = localHttp && (page === "status" || page === "sockets")
  const { theme, setTheme } = useTheme()
  const [sections, setSections] = useState<StatusSection[]>(() =>
    projectNativeStatus(null)
  )
  const [connected, setConnected] = useState(false)
  const [meters, setMeters] = useState<StatusSection[]>([])
  useEffect(() => {
    if (!observe) return
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function refresh() {
      try {
        const rows = await readLocalStatus(controller.signal)
        if (!controller.signal.aborted) {
          setSections(rows)
          setConnected(true)
        }
      } catch {
        if (!controller.signal.aborted) {
          setSections(projectNativeStatus(null))
          setConnected(false)
        }
      } finally {
        if (!controller.signal.aborted) timer = setTimeout(refresh, 2000)
      }
    }
    void refresh()
    return () => {
      controller.abort()
      clearTimeout(timer)
    }
  }, [observe])
  useEffect(() => {
    if (!observe) return
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function refreshMeters() {
      try {
        const rows = await readShellyMeters(controller.signal)
        if (!controller.signal.aborted) setMeters(rows)
      } catch {
        if (!controller.signal.aborted) setMeters(unavailableShellyMeters)
      } finally {
        if (!controller.signal.aborted) timer = setTimeout(refreshMeters, 2000)
      }
    }
    void refreshMeters()
    return () => {
      controller.abort()
      clearTimeout(timer)
    }
  }, [observe])
  const currentMeters = connected ? meters : unavailableShellyMeters(meters)
  function navigate(next: typeof page) {
    if (!observe && localHttp && (next === "status" || next === "sockets")) {
      setConnected(false)
      setSections(projectNativeStatus(null))
      setMeters(unavailableShellyMeters)
    }
    setPage(next)
  }
  return (
    <>
      <AppNavigation label="BloomML">
        <Button
          type="button"
          variant={page === "status" ? "default" : "outline"}
          aria-pressed={page === "status"}
          onClick={() => navigate("status")}
        >
          Dashboard
        </Button>
        <Button
          type="button"
          variant={page === "sockets" ? "default" : "outline"}
          aria-pressed={page === "sockets"}
          onClick={() => navigate("sockets")}
        >
          Sockets
        </Button>
        <Button
          type="button"
          variant={page === "ipo" ? "default" : "outline"}
          aria-pressed={page === "ipo"}
          onClick={() => setPage("ipo")}
        >
          IPO
        </Button>
        {localHttp && (
          <Button
            type="button"
            variant={page === "network" ? "default" : "outline"}
            aria-pressed={page === "network"}
            onClick={() => setPage("network")}
          >
            Network
          </Button>
        )}
        {onLogout && (
          <Button type="button" variant="outline" onClick={onLogout}>
            Log out
          </Button>
        )}
        <Button
          type="button"
          variant="outline"
          onClick={() =>
            setTheme(
              theme === "dark" ? "light" : theme === "light" ? "system" : "dark"
            )
          }
          aria-label="Change theme"
        >
          Theme: {theme}
        </Button>
      </AppNavigation>
      <div hidden={page !== "status"}>
        <AppPage>
          <AppPageHeader
            title="BloomML"
            badges={
              <Badge variant="outline">
                {connected ? "Connected" : "Offline"}
              </Badge>
            }
          />
          <NativeStatusCards sections={[...sections, ...currentMeters]} />
        </AppPage>
      </div>
      {localHttp && page === "sockets" && (
        <AppPage>
          <AppPageHeader
            title="Sockets"
            description="Meter readings, output evidence and explicitly admitted manual RF commands."
            badges={
              <Badge variant="outline">
                {connected ? "Connected" : "Offline"}
              </Badge>
            }
          />
          <NativeStatusCards
            sections={projectDeviceSections(sections, currentMeters)}
          />
          <LocalRfSocketControls connected={connected} />
        </AppPage>
      )}
      {!localHttp && (
        <div hidden={page !== "sockets"}>
          <NativeSocketsPage onSessionExpired={onSessionExpired} />
        </div>
      )}
      {localHttp && page === "network" && <NativeNetworkPage />}
      <div hidden={page !== "ipo"}>
        <IpoSetupPage showResearchLinks={false} />
      </div>
    </>
  )
}

// Local HTTP opens directly; historical HTTPS preview remains separate.
export function NativeAdminPreview() {
  const [authenticated, setAuthenticated] = useState(false)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const inFlight = useRef(false)

  async function login(password: string) {
    if (inFlight.current) return
    if (!validNativePassword(password)) {
      setMessage("Enter a password of 16–64 UTF-8 bytes.")
      return
    }
    inFlight.current = true
    setBusy(true)
    setMessage("")
    try {
      await nativeSession("login", password)
      setAuthenticated(true)
    } catch {
      setMessage("Login failed or controller unavailable.")
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  async function logout() {
    if (inFlight.current) return
    inFlight.current = true
    setAuthenticated(false)
    setBusy(true)
    setMessage("")
    try {
      await nativeSession("logout")
    } catch {
      setMessage("Local panel closed. Server logout could not be confirmed.")
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  if (window.location.protocol !== "https:") return <NativeAdminPanel />
  if (authenticated)
    return (
      <NativeAdminPanel
        onLogout={() => void logout()}
        onSessionExpired={() => {
          setAuthenticated(false)
          setMessage("Session expired. Log in again.")
        }}
      />
    )
  return (
    <AppPage>
      <AppPageHeader title="BloomML" />
      <Card>
        <CardHeader>
          <CardTitle>Log in</CardTitle>
        </CardHeader>
        <CardContent>
          <form
            onSubmit={(event) => {
              event.preventDefault()
              const form = event.currentTarget
              const password = String(new FormData(form).get("password") ?? "")
              form.reset()
              void login(password)
            }}
          >
            <Input
              name="password"
              type="password"
              autoComplete="current-password"
              aria-label="Controller password"
              required
              disabled={busy}
            />
            <Button type="submit" disabled={busy}>
              {busy ? "Working…" : "Log in"}
            </Button>
          </form>
          {message && <p role="status">{message}</p>}
        </CardContent>
      </Card>
    </AppPage>
  )
}
