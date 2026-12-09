import { AppPage, AppPageHeader, AppStyled } from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import {
  Card,
  CardHeader,
  CardTitle,
  CardDescription,
} from "@/components/ui/card"
import { projectDeviceSections } from "@/domain/native-status-view"
import type { StatusSection } from "@/domain/native-status-view"
import { NativeStatusCards } from "./status-cards"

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
    (section) =>
      section !== sensors &&
      section.kind !== "output" &&
      (!localHttp || section.title !== "Urządzenie")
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
      {localHttp ? (
        <NativeStatusCards sections={overview} />
      ) : (
        <AppStyled layout="gridGap4MdGridCols2">
          <NativeStatusCards sections={overview} />
        </AppStyled>
      )}
      {!localHttp && (
        <NativeStatusCards sections={projectDeviceSections(sections, meters)} />
      )}
    </>
  )
}

export function NativeDiagnostics({
  sections,
  connected,
}: {
  sections: StatusSection[]
  connected: boolean
}) {
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Diagnostyka"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        }
      />
      <NativeStatusCards
        sections={sections.filter((section) => section.title === "Urządzenie")}
      />
    </AppPage>
  )
}

export function NativeDashboard({
  sections,
  currentMeters,
  connected,
  localHttp,
}: {
  sections: StatusSection[]
  currentMeters: StatusSection[]
  connected: boolean
  localHttp: boolean
}) {
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Dashboard"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        }
      />
      <DashboardOverview
        sections={sections}
        meters={currentMeters}
        localHttp={localHttp}
      />
    </AppPage>
  )
}
