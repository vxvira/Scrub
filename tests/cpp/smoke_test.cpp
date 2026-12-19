#include <scrub/table.hpp>
#include "check.hpp"
using namespace scrub;

TEST(core_basics) {
  CHECK(is_nan(NaN));
  CHECK(!is_nan(1.0));
  Matrix m = Matrix::identity(3);
  CHECK(m(1, 1) == 1.0 && m(0, 1) == 0.0);
}

TEST(table_builder_and_columns) {
  TableBuilder tb("trades", {{"time", Dtype::Time}, {"entry", Dtype::F64}, {"outcome", Dtype::Text}, {"held", Dtype::I64}});
  tb.row(static_cast<i64>(1000), 4500.25, std::string("win"), 12);
  tb.row(static_cast<i64>(2000), 4501.5, std::string("loss"), 3);
  Table t = tb.finish();
  CHECK(t.rows == 2);
  CHECK(t.at("entry").get_f64(1) == 4501.5);
  CHECK(t.at("outcome").get_text(0) == "win");
  CHECK(t.at("held").get_i64(0) == 12);
  CHECK(t.at("held").get_f64(5) != t.at("held").get_f64(5));  // out of range -> NaN
  CHECK(t.find("nope") == -1);
}
