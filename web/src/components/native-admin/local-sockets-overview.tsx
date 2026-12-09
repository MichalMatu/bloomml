import type { ReactNode } from "react"
import {
  AppPage,
  AppPageHeader,
  AppSection,
  AppSectionTitle,
  AppStyled,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { projectDeviceSections } from "@/domain/native-status-view"
import type { StatusSection } from "@/domain/native-status-view"
import { NativeStatusCards } from "./status-cards"

export function LocalSocketsOverview({
  sections,
  currentMeters,
  connected,
  children,
}: {
  sections: StatusSection[]
  currentMeters: StatusSection[]
  connected: boolean
  children: ReactNode
}) {
  return (
    <AppPage width="wide">
      <AppPageHeader
        title="Sockets"
        badges={
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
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
          <NativeStatusCards sections={projectDeviceSections(sections, [])} />
        </AppStyled>
      </AppSection>
      {children}
    </AppPage>
  )
}
