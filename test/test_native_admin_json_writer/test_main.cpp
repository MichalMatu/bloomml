#include "climate/runtime/admin/StatusJsonWriter.h"

#include <cstdlib>
#include <limits>

using namespace growbox::app::climate_io::runtime::admin;

namespace {
void check(bool condition) {
  if (!condition)
    std::abort();
}

void testWriter() {
  char buffer[128]{};
  StatusJsonWriter writer(buffer, sizeof(buffer));
  writer.raw("{");
  writer.key("boot_id");
  writer.bootId(1U);
  writer.raw(",");
  writer.key("generation");
  writer.integer(kMaxWireInteger);
  writer.raw(",");
  writer.key("value");
  writer.number(-1.25F);
  writer.raw(",");
  writer.key("available");
  writer.boolean(true);
  writer.raw("}");
  check(writer.valid());
  check(std::strcmp(buffer, "{\"boot_id\":\"0000000000000001\",\"generation\":9007199254740991,"
                            "\"value\":-1.25,\"available\":true}") == 0);
  check(writer.size() == std::strlen(buffer));

  char exact[5]{};
  StatusJsonWriter bounded(exact, sizeof(exact));
  bounded.null();
  check(bounded.valid() && bounded.size() == 4U);
  bounded.raw(" ");
  check(!bounded.valid() && bounded.size() == 0U && exact[0] == '\0');
  StatusJsonWriter invalid(buffer, sizeof(buffer));
  invalid.number(std::numeric_limits<float>::quiet_NaN());
  check(!invalid.valid() && buffer[0] == '\0');
  StatusJsonWriter range(buffer, sizeof(buffer));
  range.integer(kMaxWireInteger + 1U);
  check(!range.valid());
  StatusJsonWriter level(buffer, sizeof(buffer));
  level.level(1.01F);
  check(!level.valid());
  StatusJsonWriter token(buffer, sizeof(buffer));
  token.token("bad token");
  check(!token.valid());
  StatusJsonWriter no_buffer(nullptr, 0U);
  check(!no_buffer.valid());
}
} // namespace

int main() {
  testWriter();
}
