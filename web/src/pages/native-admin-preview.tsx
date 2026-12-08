import { useEffect, useRef, useState } from "react"

import {
  AppDashboardShell,
  AppPage,
  AppPageHeader,
  AppStyled,
  AppMutedText,
  AppSection,
  AppSectionTitle,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardHeader,
  CardTitle,
  CardContent,
  CardDescription,
} from "@/components/ui/card"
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
import { readLocalObservation } from "@/domain/native-local-status"
import { unavailableShellyMeters } from "@/domain/native-shelly-meters"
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

// Dashboard-01 metric-card composition. Reuse the existing Nova primitives
// and shared responsive grids; presentation only, no new status authority.
function DashboardOverview({
  sections,
  meters,
  localHttp,
}: {
  sections: StatusSection[]
  meters: StatusSection[]
  localHttp: boolean
}) {
  const sensors = sections.find((section) => section.title === "Czujniki")
  const overview = sections.filter(
    (section) => section !== sensors && section.kind !== "output"
  )
  return (
    <>
      <AppStyled layout="gridGap3MdGridCols3">
        {sensors?.rows.map((field) => (
          <Card key={field.label}>
            <CardHeader>
              <CardDescription>{field.label}</CardDescription>
              <CardTitle>
                <AppStyled as="span" layout="text2xlFontSemibold">
                  {field.value}
                </AppStyled>
              </CardTitle>
            </CardHeader>
          </Card>
        ))}
      </AppStyled>
      <AppStyled layout="gridGap4MdGridCols2">
        <NativeStatusCards sections={overview} />
      </AppStyled>
      {!localHttp && (
        <NativeStatusCards sections={projectDeviceSections(sections, meters)} />
      )}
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
        await readLocalObservation(
          controller.signal,
          (rows) => {
            setSections(rows ?? projectNativeStatus(null))
            setConnected(rows !== null)
          },
          (rows) => {
            if (rows === null) setMeters(unavailableShellyMeters)
            else setMeters(rows)
          }
        )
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
    <AppDashboardShell
      page={page}
      onNavigate={navigate}
      localHttp={localHttp}
      theme={theme}
      onThemeChange={() =>
        setTheme(
          theme === "dark" ? "light" : theme === "light" ? "system" : "dark"
        )
      }
      onLogout={onLogout}
    >
      <div hidden={page !== "status"}>
        <AppPage width="wide">
          <AppPageHeader
            title="Dashboard"
            badges={
              <Badge variant="outline">
                {connected ? "Connected" : "Offline"}
              </Badge>
            }
          />
          <DashboardOverview
            sections={sections}
            meters={currentMeters}
            localHttp={localHttp}
          />
        </AppPage>
      </div>
      {localHttp && page === "sockets" && (
        <AppPage width="wide">
          <AppPageHeader
            title="Sockets"
            badges={
              <Badge variant="outline">
                {connected ? "Connected" : "Offline"}
              </Badge>
            }
          />
          {currentMeters.length > 0 && (
            <AppSection>
              <AppSectionTitle>Gniazdka Shelly</AppSectionTitle>
              <AppStyled layout="gridGap4MdGridCols2">
                <NativeStatusCards sections={currentMeters} />
              </AppStyled>
            </AppSection>
          )}
          <AppSection>
            <AppSectionTitle>Wyjścia sterownika</AppSectionTitle>
            <AppStyled layout="gridGap4MdGridCols2">
              <NativeStatusCards
                sections={projectDeviceSections(sections, [])}
              />
            </AppStyled>
          </AppSection>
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
    </AppDashboardShell>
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
