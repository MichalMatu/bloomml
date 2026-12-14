import type { StatusSection } from "@/domain/native-status-view"
import { useEffect, useRef, useState } from "react"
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
import {
  collectNativeHistory,
  readNativeHistory,
} from "@/domain/native-history-client"
import type {
  HistoryExportProgress,
  HistoryPage,
} from "@/domain/native-history-client"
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
  const [loaded, setResult] = useState<HistoryPage | null>(null)
  const result = loaded?.requestedCursor === (cursor ?? null) ? loaded : null
  const catalog = cursor?.startsWith("catalog:") ?? false
  const [state, setState] = useState<"loading" | "ready" | "unavailable">(
    "loading"
  )
  const [range, setRange] = useState("all")
  const [updating, setUpdating] = useState(true)
  const [exporting, setExporting] = useState(false)
  const [exportProgress, setExportProgress] = useState<HistoryExportProgress>({ bytes: 0, sessions: 0 })
  const [exportMessage, setExportMessage] = useState("")
  const exportAbort = useRef<AbortController | null>(null)
  const readAbort = useRef<AbortController | null>(null)
  useEffect(() => () => {
    const current = exportAbort.current
    exportAbort.current = null
    current?.abort()
  }, [])
  useEffect(() => {
    if (exporting) return
    const controller = new AbortController()
    readAbort.current = controller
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
      if (readAbort.current === controller) readAbort.current = null
      clearTimeout(timer)
    }
  }, [revision, cursor, exporting])
  function selectPage(next?: string) {
    if (next === cursor) {
      refresh()
      return
    }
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
  function download(blob: Blob, name: string) {
    const url = URL.createObjectURL(blob)
    const link = document.createElement("a")
    link.href = url
    link.download = name
    link.click()
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  }
  function exportPage() {
    if (!result?.raw) return
    download(new Blob([result.raw], { type: "application/x-ndjson" }),
      cursor ? "bloomml-" + cursor.replace(":", "-") + ".ndjson" : "bloomml-recent-sd.ndjson")
  }
  async function exportHistory() {
    if (exportAbort.current) return
    const controller = new AbortController()
    exportAbort.current = controller
    readAbort.current?.abort()
    setExportProgress({ bytes: 0, sessions: 0 })
    setExportMessage("")
    setExporting(true)
    try {
      const session = cursor?.slice(0, 8)
      const blob = await collectNativeHistory(
        controller.signal,
        catalog ? { archive: true } : { session },
        setExportProgress
      )
      if (!controller.signal.aborted && exportAbort.current === controller) {
        download(blob, catalog ? "bloomml-sd-archive.ndjson" :
          "bloomml-session-" + (session ?? "current") + ".ndjson")
        setExportMessage("Export prepared.")
      }
    } catch (error) {
      if (exportAbort.current === controller)
        setExportMessage(controller.signal.aborted ? "Export cancelled." :
          error instanceof Error ? error.message : "Export failed.")
    } finally {
      if (exportAbort.current === controller) {
        exportAbort.current = null
        setExporting(false)
      }
    }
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
              <Button variant="outline" onClick={() => selectPage()} disabled={exporting}>
                Latest
              </Button>
            )}
            <Button variant="outline" onClick={() => selectPage("catalog:start")} disabled={exporting}>
              Sessions
            </Button>
            <Button
              variant="outline"
              onClick={() => selectPage(result?.olderCursor ?? undefined)}
              disabled={exporting || updating || state !== "ready" || !result?.olderCursor}
            >
              {catalog ? "More sessions" : "Older"}
            </Button>
            <Button variant="outline" onClick={refresh} disabled={exporting || updating}>
              Refresh
            </Button>
            <Button
              variant="outline"
              onClick={exportPage}
              disabled={exporting || catalog || !result?.raw}
            >
              Export page
            </Button>
            <Button
              variant="outline"
              onClick={() => exporting ? exportAbort.current?.abort() : void exportHistory()}
              disabled={!exporting && (updating || state !== "ready" || !result)}
            >
              {exporting ? "Cancel export" : catalog ? "Export archive" : "Export session"}
            </Button>
          </>
        }
      />
      <AppStack>
        {logger && <AppMutedText>{logger}</AppMutedText>}
        {exporting && (
          <AppPageLoading inline>
            Exporting · {(exportProgress.bytes / 1048576).toFixed(2)} MiB · {exportProgress.sessions} sessions · 32 MiB limit
          </AppPageLoading>
        )}
        {exportMessage && <p role="status">{exportMessage}</p>}}
        <AppStyled layout="flexItemsCenterJustifyBetweenGap3">
          <AppMutedText>
            {catalog
              ? "Retained SD sessions · identifier order"
              : cursor
                ? "SD records · session " + cursor.slice(0, 8)
                : "Recent SD records · current session"}
          </AppMutedText>
          {!catalog && (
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
          )}
        </AppStyled>
        {catalog && result?.sessions && (
          result.sessions.length ? (
            <Select value="" disabled={exporting} onValueChange={(id) => selectPage(id + ":latest")}>
              <SelectTrigger aria-label="Retained SD session">
                <SelectValue placeholder="Select session" />
              </SelectTrigger>
              <SelectContent>
                {result.sessions.map((id) => (
                  <SelectItem key={id} value={id}>{id}</SelectItem>
                ))}
              </SelectContent>
            </Select>
          ) : <AppMutedText>No retained sessions in this page.</AppMutedText>
        )}
        {result?.olderUnavailable && (
          <AppMutedText>Older records unavailable.</AppMutedText>
        )}
        {!exporting && updating && !result && (
          <AppPageLoading inline>Reading SD history…</AppPageLoading>
        )}
        {state === "unavailable" && !result && !updating && (
          <AppMutedText>
            History unavailable. Retrying automatically.
          </AppMutedText>
        )}
        {result && state === "unavailable" && (
          <AppMutedText>Showing last loaded history · retrying</AppMutedText>
        )}
        {!catalog && state === "ready" && !updating && charts.length === 0 && (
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
