#include "climate/output/control/OutputManualControl.h"
#include "climate/runtime/console/Stage28ServiceConsoleCommand.h"
#include "climate/runtime/console/Stage28ServiceConsoleOutputCommands.h"
#include "climate/runtime/console/Stage28ServiceConsoleRouter.h"
#include <cassert>
#include <cstring>
#include <string>
using namespace growbox::app::climate_io::runtime;
namespace {
void testReadOnlyMenuCommands() {
  assert(parseServiceConsoleCommand("help").kind == ServiceConsoleCommandKind::Help);
  assert(parseServiceConsoleCommand("status").kind == ServiceConsoleCommandKind::Status);
  assert(parseServiceConsoleCommand("sensors").kind == ServiceConsoleCommandKind::Sensors);
  assert(parseServiceConsoleCommand("rf list").kind == ServiceConsoleCommandKind::RfList);
}
void testAutomationCommands() {
  auto c = parseServiceConsoleCommand("automation");
  assert(c.kind == ServiceConsoleCommandKind::AutomationStatus);
  c = parseServiceConsoleCommand("automation status");
  assert(c.kind == ServiceConsoleCommandKind::AutomationStatus);
  c = parseServiceConsoleCommand("AUTOMATION ON");
  assert(c.kind == ServiceConsoleCommandKind::AutomationEnable);
  c = parseServiceConsoleCommand("automation off");
  assert(c.kind == ServiceConsoleCommandKind::AutomationDisable);
  assert(parseServiceConsoleCommand("automation maybe").kind == ServiceConsoleCommandKind::Invalid);
}
void testMaintenanceCommands() {
  auto c = parseServiceConsoleCommand("maintenance");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceStatus);
  c = parseServiceConsoleCommand("maintenance status");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceStatus);
  c = parseServiceConsoleCommand("maintenance enter");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceEnter);
  c = parseServiceConsoleCommand("maintenance exit");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceExit);
  c = parseServiceConsoleCommand("rf raw lamp on");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceRawOutput &&
         c.device == ServiceConsoleRfDevice::Lamp && c.state == ServiceConsoleRfState::On);
  c = parseServiceConsoleCommand("RF RAW FAN OFF");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceRawOutput &&
         c.device == ServiceConsoleRfDevice::Fan && c.state == ServiceConsoleRfState::Off);
  assert(parseServiceConsoleCommand("rf raw lamp maybe").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("maintenance maybe").kind ==
         ServiceConsoleCommandKind::Invalid);
}
void testSocketCommands() {
  auto c = parseServiceConsoleCommand("socket identify fan");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceIdentify &&
         c.device == ServiceConsoleRfDevice::Fan);
  c = parseServiceConsoleCommand("socket set humidifier off");
  assert(c.kind == ServiceConsoleCommandKind::MaintenanceRawOutput &&
         c.device == ServiceConsoleRfDevice::Humidifier && c.state == ServiceConsoleRfState::Off);
  assert(parseServiceConsoleCommand("socket status").kind ==
         ServiceConsoleCommandKind::MaintenanceStatus);
  assert(parseServiceConsoleCommand("socket identify all").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("socket identify fan 999").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("socket set fan toggle").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(serviceConsoleCommandDomain(ServiceConsoleCommandKind::MaintenanceIdentify) ==
         ServiceConsoleCommandDomain::Output);
}
void testSupervisedManualOutputCommands() {
  auto c = parseServiceConsoleCommand("output lamp on");
  assert(c.kind == ServiceConsoleCommandKind::ManualOutput &&
         c.device == ServiceConsoleRfDevice::Lamp && c.state == ServiceConsoleRfState::On);
  c = parseServiceConsoleCommand("OUTPUT FAN OFF");
  assert(c.kind == ServiceConsoleCommandKind::ManualOutput &&
         c.device == ServiceConsoleRfDevice::Fan && c.state == ServiceConsoleRfState::Off);
  c = parseServiceConsoleCommand("rf humidifier on");
  assert(c.kind == ServiceConsoleCommandKind::ManualOutput &&
         c.device == ServiceConsoleRfDevice::Humidifier && c.state == ServiceConsoleRfState::On);
  assert(parseServiceConsoleCommand("output rx").kind == ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("output lamp maybe").kind ==
         ServiceConsoleCommandKind::Invalid);
}
class CaptureSink final : public ServiceConsoleTextSink {
public:
  void writeText(const char* text) noexcept override {
    if (text)
      value += text;
  }
  std::string value;
};
void testHeldHandlerAdmission() {
  namespace o = growbox::app::output;
  const auto config = o::makeSafeDefaultOutputPolicyConfig(1U, 2U, 3U);
  o::OutputSupervisorLifecycle lifecycle(config);
  o::OutputManualControl control(config, lifecycle);
  bool real = false;
  CaptureSink sink;
  Stage28ServiceConsoleOutputCommands handler({&real, nullptr, &control, nullptr}, sink);
  auto send = [&](const char* line) {
    sink.value.clear();
    assert(handler.handle(parseServiceConsoleCommand(line), 1000U));
  };
  lifecycle.apply(o::OutputLifecycleCommand::BeginArming);
  lifecycle.apply(o::OutputLifecycleCommand::ArmingSucceeded);
  send("output fan hold on");
  assert(sink.value.find("accepted=0") != std::string::npos);
  assert(!control.held(o::OutputEndpointRole::ExhaustFan));
  real = true; // host-only fixture, no real transport or hardware.
  send("output fan hold on");
  assert(sink.value.find("accepted=1") != std::string::npos);
  assert(sink.value.find("physical_state=unconfirmed") != std::string::npos);
  assert(control.held(o::OutputEndpointRole::ExhaustFan));
  send("output humidifier hold off");
  assert(control.held(o::OutputEndpointRole::Humidifier));
  send("output fan status");
  assert(sink.value.find("mode=manual intent=on") != std::string::npos);
  send("output fan auto");
  assert(!control.held(o::OutputEndpointRole::ExhaustFan));
  assert(control.held(o::OutputEndpointRole::Humidifier));
  lifecycle.apply(o::OutputLifecycleCommand::EnterFault);
  send("output fan hold on");
  assert(sink.value.find("accepted=0") != std::string::npos);
  assert(sink.value.find("mode=locked") != std::string::npos);
  o::ManualIntent intent{};
  assert(!control.consume(intent));
}
void testHeldOwnerCommands() {
  auto c = parseServiceConsoleCommand("output fan hold on");
  assert(c.kind == ServiceConsoleCommandKind::ManualHold &&
         c.device == ServiceConsoleRfDevice::Fan && c.state == ServiceConsoleRfState::On);
  c = parseServiceConsoleCommand("OUTPUT HUMIDIFIER HOLD OFF");
  assert(c.kind == ServiceConsoleCommandKind::ManualHold &&
         c.device == ServiceConsoleRfDevice::Humidifier && c.state == ServiceConsoleRfState::Off);
  assert(parseServiceConsoleCommand("output lamp auto").kind ==
         ServiceConsoleCommandKind::ManualAuto);
  assert(parseServiceConsoleCommand("output fan status").kind ==
         ServiceConsoleCommandKind::ManualStatus);
  for (const char* invalid : {"output fan hold", "output fan hold auto", "output all auto",
                              "output fan auto on", "rf fan auto"})
    assert(parseServiceConsoleCommand(invalid).kind == ServiceConsoleCommandKind::Invalid);
  for (auto kind : {ServiceConsoleCommandKind::ManualHold, ServiceConsoleCommandKind::ManualAuto,
                    ServiceConsoleCommandKind::ManualStatus})
    assert(serviceConsoleCommandDomain(kind) == ServiceConsoleCommandDomain::Output);
}
void testRfReceiveTimeoutBounds() {
  auto c = parseServiceConsoleCommand("rf rx");
  assert(c.kind == ServiceConsoleCommandKind::RfReceive && c.timeout_ms == 1000U);
  assert(parseServiceConsoleCommand("rf rx 49").kind == ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("rf rx 5001").kind == ServiceConsoleCommandKind::Invalid);
}
void testRtcSetUnixCommand() {
  auto c = parseServiceConsoleCommand("rtc set-unix 1788589800");
  assert(c.kind == ServiceConsoleCommandKind::RtcSetUnix && c.unix_time_s == 1788589800ULL);
  assert(parseServiceConsoleCommand("rtc set-unix -1").kind == ServiceConsoleCommandKind::Invalid);
}
void testSdLogCommands() {
  assert(parseServiceConsoleCommand("sdlog status").kind == ServiceConsoleCommandKind::SdLogStatus);
  assert(parseServiceConsoleCommand("sdlog list").kind == ServiceConsoleCommandKind::SdLogList);
  assert(parseServiceConsoleCommand("sdlog selftest").kind ==
         ServiceConsoleCommandKind::SdLogSelfTest);
  auto c = parseServiceConsoleCommand("sdlog read B37B41D6.JL 0 384");
  assert(c.kind == ServiceConsoleCommandKind::SdLogRead);
  assert(std::strcmp(c.filename.data(), "B37B41D6.JL") == 0);
  assert(c.offset == 0U && c.length == 384U);
  assert(parseServiceConsoleCommand("sdlog read ../secret 0 10").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("sdlog read B37B41D6.JL 0 0").kind ==
         ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("sdlog read B37B41D6.JL 0 385").kind ==
         ServiceConsoleCommandKind::Invalid);
}
void testInvalidCommandsFailClosed() {
  assert(parseServiceConsoleCommand(nullptr).kind == ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("").kind == ServiceConsoleCommandKind::None);
  assert(parseServiceConsoleCommand("rf lamp maybe").kind == ServiceConsoleCommandKind::Invalid);
  assert(parseServiceConsoleCommand("sdlog erase all").kind == ServiceConsoleCommandKind::Invalid);
}
void testCommandDomains() {
  const auto expect = [](ServiceConsoleCommandKind kind, ServiceConsoleCommandDomain domain) {
    assert(serviceConsoleCommandDomain(kind) == domain);
  };
  expect(ServiceConsoleCommandKind::None, ServiceConsoleCommandDomain::None);
  expect(ServiceConsoleCommandKind::Help, ServiceConsoleCommandDomain::Builtin);
  expect(ServiceConsoleCommandKind::Status, ServiceConsoleCommandDomain::System);
  expect(ServiceConsoleCommandKind::Sensors, ServiceConsoleCommandDomain::System);
  expect(ServiceConsoleCommandKind::RfList, ServiceConsoleCommandDomain::System);
  expect(ServiceConsoleCommandKind::RfReceive, ServiceConsoleCommandDomain::System);
  expect(ServiceConsoleCommandKind::RtcSetUnix, ServiceConsoleCommandDomain::System);
  expect(ServiceConsoleCommandKind::ManualOutput, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::AutomationStatus, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::AutomationEnable, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::AutomationDisable, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::MaintenanceStatus, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::MaintenanceEnter, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::MaintenanceExit, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::MaintenanceRawOutput, ServiceConsoleCommandDomain::Output);
  expect(ServiceConsoleCommandKind::SdLogStatus, ServiceConsoleCommandDomain::Storage);
  expect(ServiceConsoleCommandKind::SdLogList, ServiceConsoleCommandDomain::Storage);
  expect(ServiceConsoleCommandKind::SdLogRead, ServiceConsoleCommandDomain::Storage);
  expect(ServiceConsoleCommandKind::SdLogSelfTest, ServiceConsoleCommandDomain::Storage);
  expect(ServiceConsoleCommandKind::Invalid, ServiceConsoleCommandDomain::Invalid);
  expect(static_cast<ServiceConsoleCommandKind>(255U), ServiceConsoleCommandDomain::Invalid);
}
} // namespace
int main() {
  testReadOnlyMenuCommands();
  testAutomationCommands();
  testMaintenanceCommands();
  testSocketCommands();
  testSupervisedManualOutputCommands();
  testHeldOwnerCommands();
  testHeldHandlerAdmission();
  testRfReceiveTimeoutBounds();
  testRtcSetUnixCommand();
  testSdLogCommands();
  testInvalidCommandsFailClosed();
  testCommandDomains();
  return 0;
}
