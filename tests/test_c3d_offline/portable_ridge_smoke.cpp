#include <array>
#include <cassert>
#include <cmath>
#include "PortableRidgePredictor.h"

int main() {
  constexpr std::size_t kFeatures = 4;
  constexpr std::size_t kOutputs = 3;
  const std::array<float, kFeatures> x{1.0F, -2.0F, 0.5F, 4.0F};
  const std::array<float, kFeatures * kOutputs> w{
      0.1F, 0.2F, 0.3F, 0.4F, 0.5F, 0.6F,
      0.7F, 0.8F, 0.9F, 1.0F, 1.1F, 1.2F};
  const std::array<float, kOutputs> base{20.0F, 50.0F, 700.0F};
  const std::array<float, kOutputs> scale{1.0F, 5.0F, 100.0F};
  std::array<float, kOutputs> y{};
  assert(growbox::climate::portableRidgePredict(x, w, base, scale, y));
  assert(std::fabs(y[0] - 23.65F) < 1e-5F);
  assert(std::fabs(y[1] - 70.0F) < 1e-5F);
  assert(std::fabs(y[2] - 1135.0F) < 1e-4F);
  auto invalid = x;
  invalid[2] = NAN;
  const auto previous = y;
  assert(!growbox::climate::portableRidgePredict(invalid, w, base, scale, y));
  assert(y == previous);  // failure leaves caller's output unchanged
  return 0;
}
