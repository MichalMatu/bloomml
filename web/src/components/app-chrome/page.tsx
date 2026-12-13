import { useContext } from "react"
import { LoaderCircle } from "lucide-react"
import type { ReactNode } from "react"
import { createPortal } from "react-dom"
import { NavbarContext } from "./navbar-context"

import { cn } from "@/lib/utils"

const PAGE_WIDTH_CLASS = {
  standard: "max-w-3xl",
  wide: "app-page-wide",
} as const

export type AppPageWidth = keyof typeof PAGE_WIDTH_CLASS

export function AppPage({
  width = "standard",
  children,
}: {
  width?: AppPageWidth
  children: ReactNode
}) {
  const navbar = useContext(NavbarContext)
  return (
    <div
      className={cn(
        "mx-auto flex w-full min-w-0 flex-col gap-6 p-6",
        !navbar && "min-h-svh",
        PAGE_WIDTH_CLASS[width]
      )}
    >
      {children}
    </div>
  )
}

export function AppPageHeader({
  title,
  badges,
  description,
  actions,
}: {
  title: ReactNode
  badges?: ReactNode
  description?: ReactNode
  actions?: ReactNode
}) {
  const navbar = useContext(NavbarContext)
  if (navbar) {
    if (title !== navbar.title) return null
    return (
      <>
        {navbar.target && (badges != null || actions != null)
          ? createPortal(
              <>
                {badges}
                {actions}
              </>,
              navbar.target
            )
          : null}
        {description != null ? (
          <p className="text-sm leading-relaxed text-muted-foreground">
            {description}
          </p>
        ) : null}
      </>
    )
  }
  return (
    <header className="flex flex-col gap-3">
      <div className="flex flex-wrap items-center gap-2">
        <h1 className="text-xl font-semibold tracking-tight">{title}</h1>
        {badges}
      </div>
      {description != null ? (
        <p className="text-sm leading-relaxed text-muted-foreground">
          {description}
        </p>
      ) : null}
      {actions != null ? <div>{actions}</div> : null}
    </header>
  )
}

export function AppPageFooter({ children }: { children: ReactNode }) {
  return (
    <footer className="pb-8 text-xs text-muted-foreground">{children}</footer>
  )
}

export function AppPageLoading({
  children,
  inline = false,
}: {
  children?: ReactNode
  inline?: boolean
}) {
  const content = (
    <div
      role="status"
      className={cn(
        "flex items-center justify-center gap-2 text-sm text-muted-foreground",
        inline ? "py-4" : "flex-1 py-24"
      )}
    >
      <LoaderCircle aria-hidden="true" className="size-4 animate-spin" />
      {children ?? "Loading…"}
    </div>
  )
  return inline ? content : <AppPage>{content}</AppPage>
}
