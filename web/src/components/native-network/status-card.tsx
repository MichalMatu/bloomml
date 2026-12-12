import { AppCardBody, AppMutedText, AppStyled } from "@/components/app-chrome"
import { RefreshCw } from "lucide-react"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardContent,
  CardHeader,
  CardTitle,
  CardAction,
} from "@/components/ui/card"
import { wifiModeLabels } from "@/domain/native-network"
import type { NetworkStatus } from "@/domain/native-network"

export function NetworkStatusCard({
  status,
  lastStatus,
  refresh,
}: {
  status: NetworkStatus | null
  lastStatus: NetworkStatus | null
  refresh: () => void
}) {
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
  const previous = lastStatus?.operation === "saved" ? lastStatus.sta_ip : null
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>Wi-Fi status</CardTitle>
        <CardAction>
          <Button
            variant="ghost"
            type="button"
            size="icon"
            aria-label="Refresh"
            onClick={refresh}
          >
            <RefreshCw />
          </Button>
        </CardAction>
      </CardHeader>
      <CardContent>
        <AppCardBody variant="stack">
          <dl>
            {rows.map(([label, value]) => (
              <AppStyled layout="flexItemsCenterJustifyBetweenGap3" key={label}>
                <dt>{label}</dt>
                <dd>
                  <AppMutedText>{value}</AppMutedText>
                </dd>
              </AppStyled>
            ))}
          </dl>
          {previous && (
            <AppMutedText>
              Last confirmed station address:{" "}
              <a href={"http://" + previous + "/"}>http://{previous}/</a>
            </AppMutedText>
          )}
        </AppCardBody>
      </CardContent>
    </Card>
  )
}
