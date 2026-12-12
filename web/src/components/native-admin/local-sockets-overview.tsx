import type { ReactNode } from "react"
import {
  AppStack,
  AppSection,
  AppSectionTitle,
  AppStyled,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { liveOutputSections } from "@/domain/native-overview"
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
  const observations = liveOutputSections(sections, currentMeters, connected)
  return (
    <AppStack>
      <AppSection>
        <AppStyled layout="flexItemsCenterJustifyBetween">
          <AppSectionTitle>Live observations</AppSectionTitle>
          <Badge variant="outline">{connected ? "Connected" : "Offline"}</Badge>
        </AppStyled>
        <AppStyled layout="gridGap3MdGridCols2">
          <NativeStatusCards sections={observations} />
        </AppStyled>
      </AppSection>
      {children}
    </AppStack>
  )
}
