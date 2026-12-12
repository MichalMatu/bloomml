import { createContext, useContext } from "react"
import type { ReactNode } from "react"
import { createPortal } from "react-dom"

export const NavbarContext = createContext<{
  page: string
  title: string
  target: HTMLDivElement | null
} | null>(null)

export function AppNavbarActions({
  page,
  children,
}: {
  page: string
  children: ReactNode
}) {
  const navbar = useContext(NavbarContext)
  if (!navbar) return <>{children}</>
  return navbar.page === page && navbar.target
    ? createPortal(children, navbar.target)
    : null
}
