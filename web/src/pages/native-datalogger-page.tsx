import type { StatusSection } from "@/domain/native-status-view"
import { useEffect, useState } from "react"
import {
  AppPage,
  AppPageHeader,
  AppPageLoading,
  AppStack,
  AppStyled,
  AppMutedText,
} from "@/components/app-chrome"
import { AppHistoryChart } from "@/components/app-chrome/history-chart"
import { Button } from "@/components/ui/button"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import {
  Select,
  SelectContent,
  SelectItem,
  SelectTrigger,
  SelectValue,
} from "@/components/ui/select"
import { readNativeHistory } from "@/domain/native-history-client"
import type { HistoryPage } from "@/domain/native-history-client"
import { historyMetrics, historySeries } from "@/domain/native-history"

export function NativeDataloggerPage({
  sections,
  connected,
}: {
  sections: StatusSection[]
  connected: boolean
}) {
  const logger = connected
    ? sections
        .find((s) => s.title === "Controller")
        ?.rows.find((r) => r.label === "Logger")?.value
    : undefined
  const [revision, setRevision] = useState(0)
  const [cursor, setCursor] = useState<string>()
  const [result, setResult] = useState<HistoryPage | null>(null)
  const [state, setState] = useState<"loading" | "ready" | "unavailable">(
    "loading"
  )
  const [range, setRange] = useState("all")
  const [updating, setUpdating] = useState(true)
  useEffect(() => {
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function read(attempt = 0) {
      setUpdating(true)
      try {
        const page = await readNativeHistory(controller.signal, cursor)
        if (controller.signal.aborted) return
        if (page) {
          setResult(page)
          setState("ready")
          setUpdating(false)
          if (!cursor) timer = setTimeout(() => void read(), 10000)
          return
        }
        if (attempt < 19) {
          timer = setTimeout(() => void read(attempt + 1), 1000)
          return
        }
      } catch {
        if (controller.signal.aborted) return
      }
      setState("unavailable")
      setUpdating(false)
      timer = setTimeout(() => void read(), 10000)
    }
    void read()
    return () => {
      controller.abort()
      clearTimeout(timer)
    }
  }, [revision, cursor])
  function selectPage(next?: string) {
    setResult(null)
    setUpdating(true)
    setState("loading")
    setCursor(next)
  }
  function refresh() {
    setUpdating(true)
    if (!result) setState("loading")
    setRevision((n) => n + 1)
  }
  function exportPage() {
    if (!result?.raw) return
    const url = URL.createObjectURL(
      new Blob([result.raw], { type: "application/x-ndjson" })
    )
    const link = document.createElement("a")
    link.href = url
    link.download = cursor ? "bloomml-sd-page.ndjson" : "bloomml-recent-sd.ndjson"
    link.click()
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  }
  const charts = historyMetrics
    .map((metric) => ({
      ...metric,
      points: historySeries(
        result?.records ?? [],
        metric.key,
        range === "all" ? Infinity : Number(range)
      ),
    }))
    .filter((metric) => metric.points.some((p) => p.y !== null))
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Datalogger"
        actions={
          <>
            {cursor && (
              <Button variant="outline" onClick={() => selectPage()}>
                Latest
              </Button>
            )}
            <Button
              variant="outline"
              onClick={() => selectPage(result?.olderCursor ?? undefined)}
              disabled={updating || state !== "ready" || !result?.olderCursor}
            >
              Older
            </Button>
            <Button variant="outline" onClick={refresh} disabled={updating}>
              Refresh
            </Button>
            <Button
              variant="outline"
              onClick={exportPage}
              disabled={!result?.raw}
            >
              Export NDJSON
            </Button>
          </>
        }
      />
      <AppStack>
        {logger && <AppMutedText>{logger}</AppMutedText>}
        <AppStyled layout="flexItemsCenterJustifyBetweenGap3">
          <AppMutedText>{cursor ? "Older SD records · current session" : "Recent SD records · current session"}</AppMutedText>
          <Select value={range} onValueChange={setRange}>
            <SelectTrigger aria-label="History range">
              <SelectValue />
            </SelectTrigger>
            <SelectContent>
              <SelectItem value="60000">Last minute</SelectItem>
              <SelectItem value="300000">Last 5 min</SelectItem>
              <SelectItem value="all">Loaded records</SelectItem>
            </SelectContent>
          </Select>
        </AppStyled>
        {result?.olderUnavailable && (
          <AppMutedText>Older records unavailable.</AppMutedText>
        )}
        {updating && !result?.raw && (
          <AppPageLoading inline>Reading SD history…</AppPageLoading>
        )}
        {state === "unavailable" && !result?.raw && !updating && (
          <AppMutedText>
            History unavailable. Retrying automatically.
          </AppMutedText>
        )}
        {result?.raw && state === "unavailable" && (
          <AppMutedText>Showing last loaded history · retrying</AppMutedText>
        )}
        {state === "ready" && !updating && charts.length === 0 && (
          <Card size="sm">
            <CardContent>
              <p role="status">No valid sensor samples in this range.</p>
            </CardContent>
          </Card>
        )}
        <AppStyled layout="gridGap3MdGridCols2">
          {charts.map((metric) => {
            const values = metric.points.flatMap((p) =>
              p.y === null ? [] : [p.y]
            )
            return (
              <Card key={metric.key} size="sm">
                <CardHeader>
                  <CardTitle>{metric.label}</CardTitle>
                </CardHeader>
                <CardContent>
                  <AppStack gap="sm">
                    <AppStyled layout="flexItemsCenterJustifyBetween">
                      <AppStyled as="span" layout="text2xlFontSemibold">
                        {values.at(-1)} {metric.unit}
                      </AppStyled>
                      <AppMutedText>
                        {Math.min(...values)}–{Math.max(...values)}{" "}
                        {metric.unit}
                      </AppMutedText>
                    </AppStyled>
                    <AppHistoryChart
                      points={metric.points}
                      label={metric.label}
                      unit={metric.unit}
                    />
                  </AppStack>
                </CardContent>
              </Card>
            )
          })}
        </AppStyled>
      </AppStack>
    </AppPage>
  )
}
