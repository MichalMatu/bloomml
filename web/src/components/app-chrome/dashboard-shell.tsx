import type { ReactNode } from "react"
import {
  LayoutDashboard,
  Plug,
  Workflow,
  Wifi,
  SunMoon,
  LogOut,
  Sprout,
} from "lucide-react"

import {
  Sidebar,
  SidebarContent,
  SidebarFooter,
  SidebarGroup,
  SidebarHeader,
  SidebarInset,
  SidebarMenu,
  SidebarMenuButton,
  SidebarMenuItem,
  SidebarProvider,
  SidebarTrigger,
  useSidebar,
} from "@/components/ui/sidebar"
import { Separator } from "@/components/ui/separator"
import { TooltipProvider } from "@/components/ui/tooltip"

type DashboardPage = "status" | "sockets" | "ipo" | "network"
type DashboardShellProps = {
  page: DashboardPage
  onNavigate: (page: DashboardPage) => void
  localHttp: boolean
  theme: string
  onThemeChange: () => void
  onLogout?: () => void
  children: ReactNode
}

const pages = [
  { id: "status", label: "Dashboard", icon: LayoutDashboard },
  { id: "sockets", label: "Sockets", icon: Plug },
  { id: "ipo", label: "IPO", icon: Workflow },
  { id: "network", label: "Network", icon: Wifi },
] as const

function DashboardNavigation({
  page,
  onNavigate,
  localHttp,
  theme,
  onThemeChange,
  onLogout,
}: Omit<DashboardShellProps, "children">) {
  const { isMobile, setOpenMobile } = useSidebar()
  return (
    <Sidebar variant="inset" collapsible="icon">
      <SidebarHeader>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              tooltip="BloomML"
              onClick={() => {
                onNavigate("status")
                if (isMobile) setOpenMobile(false)
              }}
            >
              <Sprout />
              <span>BloomML</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
        </SidebarMenu>
      </SidebarHeader>
      <SidebarContent>
        <SidebarGroup>
          <SidebarMenu>
            {pages
              .filter((item) => localHttp || item.id !== "network")
              .map((item) => (
                <SidebarMenuItem key={item.id}>
                  <SidebarMenuButton
                    isActive={page === item.id}
                    aria-pressed={page === item.id}
                    tooltip={item.label}
                    onClick={() => {
                      onNavigate(item.id)
                      if (isMobile) setOpenMobile(false)
                    }}
                  >
                    <item.icon />
                    <span>{item.label}</span>
                  </SidebarMenuButton>
                </SidebarMenuItem>
              ))}
          </SidebarMenu>
        </SidebarGroup>
      </SidebarContent>
      <SidebarFooter>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              tooltip="Change theme"
              aria-label="Change theme"
              onClick={onThemeChange}
            >
              <SunMoon />
              <span>Theme: {theme}</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
          {onLogout && (
            <SidebarMenuItem>
              <SidebarMenuButton tooltip="Log out" onClick={onLogout}>
                <LogOut />
                <span>Log out</span>
              </SidebarMenuButton>
            </SidebarMenuItem>
          )}
        </SidebarMenu>
      </SidebarFooter>
    </Sidebar>
  )
}

// Adapted dashboard-01 composition: official SidebarProvider, inset and trigger.
// Existing screen content and theme stay unchanged during shell migration.
export function AppDashboardShell({
  children,
  ...navigation
}: DashboardShellProps) {
  return (
    <TooltipProvider>
      <SidebarProvider>
        <DashboardNavigation {...navigation} />
        <SidebarInset>
          <header className="flex h-12 shrink-0 items-center gap-2 border-b px-4">
            <SidebarTrigger />
            <Separator orientation="vertical" />
          </header>
          {children}
        </SidebarInset>
      </SidebarProvider>
    </TooltipProvider>
  )
}
