import { AppActionRow, AppStack, AppPageLoading } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  AlertDialog,
  AlertDialogAction,
  AlertDialogCancel,
  AlertDialogContent,
  AlertDialogDescription,
  AlertDialogFooter,
  AlertDialogHeader,
  AlertDialogTitle,
  AlertDialogTrigger,
} from "@/components/ui/alert-dialog"
import type { useProfileApply } from "@/hooks/use-profile-apply"

export function ProfileApply({
  valid,
  dirty,
  reloadConfiguration,
  operation,
}: {
  valid: boolean
  dirty: boolean
  reloadConfiguration: () => void
  operation: ReturnType<typeof useProfileApply>
}) {
  const { busy, message, reply, run } = operation
  return (
    <AppStack>
      <AppActionRow>
        <Button
          type="button"
          disabled={busy || !dirty || !valid || !reply}
          onClick={() => void run("applyAndSave")}
        >
          Save
        </Button>
        {dirty && <span>Unsaved changes</span>}
        {dirty && reply && (
          <AlertDialog>
            <AlertDialogTrigger asChild>
              <Button variant="ghost" disabled={busy}>
                Discard changes
              </Button>
            </AlertDialogTrigger>
            <AlertDialogContent>
              <AlertDialogHeader>
                <AlertDialogTitle>Discard unsaved changes?</AlertDialogTitle>
                <AlertDialogDescription>
                  Reload the saved configuration.
                </AlertDialogDescription>
              </AlertDialogHeader>
              <AlertDialogFooter>
                <AlertDialogCancel>Cancel</AlertDialogCancel>
                <AlertDialogAction onClick={reloadConfiguration}>
                  Discard
                </AlertDialogAction>
              </AlertDialogFooter>
            </AlertDialogContent>
          </AlertDialog>
        )}
        {!dirty &&
          reply &&
          !reply.automation_requested &&
          !reply.fault_locked && (
            <Button
              variant="outline"
              disabled={busy}
              onClick={() => void run("resume")}
            >
              Resume automation
            </Button>
          )}
      </AppActionRow>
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
