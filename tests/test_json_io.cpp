#include <gtest/gtest.h>
#include "bondcore/json_io.hpp"

using namespace bondcore;

static const char* kBonds = R"json({
  "bonds": [
    {"id": "A", "issue_date": "2024-01-15", "maturity_date": "2030-01-15",
     "coupon_rate": 0.05, "frequency": 2, "day_count": "ACT/ACT ISDA",
     "bdc": "Following", "face_value": 100.0},
    {"id": "B", "issue_date": "2025-06-30", "maturity_date": "2028-12-31",
     "coupon_rate": 0.0, "frequency": 0, "day_count": "30/360 US",
     "calendar": {"name": "test", "holidays": ["2026-07-04"]}}
  ]
})json";

TEST(JsonIo, ParsesValidBonds) {
    auto bonds = parse_bonds_json(kBonds);
    ASSERT_EQ(bonds.size(), 2u);
    EXPECT_EQ(bonds[0].id, "A");
    EXPECT_EQ(bonds[0].frequency, 2);
    EXPECT_EQ(bonds[1].frequency, 0);
    EXPECT_EQ(bonds[1].day_count, DayCount::Thirty360US);
    EXPECT_TRUE(bonds[1].calendar.is_holiday(Date(2026,7,4)));
}

TEST(JsonIo, RoundTripResults) {
    auto bonds = parse_bonds_json(kBonds);
    BatchRequest req;
    req.bonds = bonds;
    req.settlement = Date(2026,1,15);
    req.mode = BatchMode::FlatYield;
    req.flat_yield = 0.05;
    auto summary = price_batch(req, 1);
    std::string out = results_to_json(summary, Date(2026,1,15));
    EXPECT_NE(out.find("\"id\": \"A\""), std::string::npos);
    EXPECT_NE(out.find("\"dirty\""), std::string::npos);
    EXPECT_NE(out.find("\"succeeded\": 2"), std::string::npos);
}

TEST(JsonIo, OptionalFieldsDefault) {
    auto bonds = parse_bonds_json(
        "{\"bonds\": [{\"id\":\"X\",\"issue_date\":\"2024-01-15\","
        "\"maturity_date\":\"2030-01-15\",\"coupon_rate\":0.05}]}");
    ASSERT_EQ(bonds.size(), 1u);
    EXPECT_EQ(bonds[0].frequency, 2);
    EXPECT_EQ(bonds[0].day_count, DayCount::ActualActualISDA);
    EXPECT_DOUBLE_EQ(bonds[0].face_value, 100.0);
    EXPECT_DOUBLE_EQ(bonds[0].redemption_pct, 100.0);
    EXPECT_FALSE(bonds[0].end_of_month);
}
