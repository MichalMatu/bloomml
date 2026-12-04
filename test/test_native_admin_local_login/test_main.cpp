#include "climate/runtime/admin/LocalLoginPolicy.h"

#include <cassert>
#include <limits>

using growbox::app::climate_io::runtime::admin::LocalLoginPolicy;

int main() {
  LocalLoginPolicy policy;
  assert(!policy.beginAttempt(0U, 0U));
  assert(policy.beginAttempt(0U, 1U));
  assert(!policy.beginAttempt(1U, 1U));
  assert(!policy.completeAttempt(2U, 1U, false));
  assert(!policy.beginAttempt(1999U, 1U));
  assert(policy.beginAttempt(2000U, 1U));
  assert(policy.completeAttempt(2100U, 1U, true));
  assert(policy.sessionWindow(2100U, 1U));
  assert(!policy.beginAttempt(3999U, 1U));
  assert(policy.beginAttempt(4000U, 1U));
  assert(!policy.completeAttempt(4001U, 1U, false));
  assert(policy.sessionWindow(4001U, 1U));
  assert(!policy.sessionWindow(2100U + LocalLoginPolicy::kSessionLifetimeMs, 1U));

  LocalLoginPolicy lifecycle;
  assert(lifecycle.beginAttempt(0U, 1U));
  assert(!lifecycle.completeAttempt(1U, 2U, true));
  assert(!lifecycle.beginAttempt(1999U, 2U));
  assert(lifecycle.beginAttempt(2000U, 2U));
  assert(lifecycle.completeAttempt(2001U, 2U, true));
  assert(!lifecycle.sessionWindow(2002U, 0U));
  assert(!lifecycle.sessionWindow(2003U, 2U));
  assert(lifecycle.beginAttempt(4000U, 3U));
  lifecycle.revoke();
  assert(!lifecycle.completeAttempt(4001U, 3U, true));
  assert(!lifecycle.sessionWindow(4002U, 3U));

  LocalLoginPolicy regression;
  assert(regression.beginAttempt(10U, 1U));
  assert(regression.completeAttempt(11U, 1U, true));
  assert(!regression.sessionWindow(10U, 1U));
  assert(!regression.sessionWindow(12U, 1U));
  assert(!regression.beginAttempt(10000U, 2U));

  LocalLoginPolicy overflow;
  assert(!overflow.beginAttempt(std::numeric_limits<std::uint64_t>::max(), 1U));
}
