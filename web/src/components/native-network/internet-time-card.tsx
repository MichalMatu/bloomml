import {
  AppActionRow,
  AppCardBody,
  AppMutedText,
  AppStyled,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardContent,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Badge } from "@/components/ui/badge"
import type { NetworkStatus } from "@/domain/native-network"

export function InternetTimeCard({
  status,
  lastStatus,
  timeRequested,
  timeMessage,
  disabled,
  changeInternetTime,
}: {
  status: NetworkStatus | null
  lastStatus: NetworkStatus | null
  timeRequested: boolean | null
  timeMessage: string
  disabled: boolean
  changeInternetTime: (enabled: boolean) => Promise<void>
}) {
  const timeState = status?.internet_time_enabled ?? null
  return (
    <Card size="sm">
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
                if (timeState !== null) void changeInternetTime(!timeState)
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
  )
}
