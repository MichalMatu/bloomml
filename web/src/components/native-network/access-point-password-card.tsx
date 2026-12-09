import {
  AppActionRow,
  AppCardBody,
  AppFormField,
  AppMutedText,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardContent,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import type { NetworkStatus } from "@/domain/native-network"

export function AccessPointPasswordCard({
  status,
  lastStatus,
  apPassword,
  setApPassword,
  apMessage,
  disabled,
  apProtected,
  changeApPassword,
}: {
  status: NetworkStatus | null
  lastStatus: NetworkStatus | null
  apPassword: string
  setApPassword: (value: string) => void
  apMessage: string
  disabled: boolean
  apProtected: boolean
  changeApPassword: (value: string) => Promise<void>
}) {
  return (
    <Card>
      <CardHeader>
        <CardTitle>Access point password</CardTitle>
        <CardDescription>Protect the BloomML access point.</CardDescription>
      </CardHeader>
      <CardContent>
        {status?.setup_access || lastStatus?.setup_access ? (
          <form
            autoComplete="off"
            onSubmit={(event) => {
              event.preventDefault()
              if (apPassword) void changeApPassword(apPassword)
            }}
          >
            <AppCardBody>
              <AppFormField label="AP password" htmlFor="ap-password">
                <Input
                  id="ap-password"
                  type="password"
                  value={apPassword}
                  disabled={disabled}
                  minLength={8}
                  maxLength={63}
                  required
                  autoComplete="new-password"
                  onChange={(event) => setApPassword(event.target.value)}
                />
              </AppFormField>
              <AppMutedText>
                An open AP is accessible to nearby devices. Set a password if
                you want to protect it. Changing security disconnects clients.
              </AppMutedText>
              <AppActionRow>
                <Button
                  type="submit"
                  disabled={disabled || apPassword.length < 8}
                >
                  Save password
                </Button>
                {apProtected && (
                  <Button
                    type="button"
                    variant="outline"
                    disabled={disabled}
                    onClick={() => void changeApPassword("")}
                  >
                    Make open
                  </Button>
                )}
              </AppActionRow>
              <div role="status" aria-live="polite">
                {apMessage}
              </div>
            </AppCardBody>
          </form>
        ) : (
          <AppMutedText>
            Join the BloomML AP to change its password.
          </AppMutedText>
        )}
      </CardContent>
    </Card>
  )
}
