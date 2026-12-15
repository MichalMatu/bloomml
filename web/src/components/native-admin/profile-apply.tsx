import { AppActionRow, AppStack, AppPageLoading } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import type { useProfileApply } from "@/hooks/use-profile-apply"

export function ProfileApply({
  operation,
}: {
  operation: ReturnType<typeof useProfileApply>
}) {
  const { busy, message, reply, run } = operation
  if (
    !busy &&
    !message &&
    reply &&
    !reply.fault_locked &&
    reply.automation_requested
  )
    return null
  return (
    <AppStack>
      {reply && !reply.automation_requested && !reply.fault_locked && (
        <AppActionRow>
          <Button
            variant="outline"
            disabled={busy}
            onClick={() => void run("resume")}
          >
            Resume automation
          </Button>
        </AppActionRow>
      )}
      {reply?.fault_locked && (
        <p role="alert">Output fault. Check Safety and Diagnostics.</p>
      )}
      {busy && <AppPageLoading inline>Working…</AppPageLoading>}
      {message && <p role="status">{message}</p>}
      {!reply && !busy && (
        <Button variant="outline" onClick={() => void run("status")}>
          Retry connection
        </Button>
      )}
    </AppStack>
  )
}
