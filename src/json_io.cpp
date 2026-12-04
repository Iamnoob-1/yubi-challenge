#include "bondcore/json_io.hpp"
#include <nlohmann/json.hpp>
#include <cstdio>
#include <set>

using nlohmann::json;

namespace bondcore {

namespace {

Date req_date(const json& j, const char* field, const std::string& ctx) {
    if (!j.contains(field) || !j[field].is_string())
        throw InputError(ctx + ": missing or non-string required field '" + field + "'");
    try {
        return Date::from_string(j[field].get<std::string>());
    } catch (const DateError& e) {
        throw InputError(ctx + ": invalid '" + field + "': " + e.what());
    }
}

double req_number(const json& j, const char* field, const std::string& ctx) {
    if (!j.contains(field) || !j[field].is_number())
        throw InputError(ctx + ": missing or non-numeric required field '" + field + "'");
    return j[field].get<double>();
}

double opt_number(const json& j, const char* field, double def, const std::string& ctx) {
    if (!j.contains(field)) return def;
    if (!j[field].is_number())
        throw InputError(ctx + ": field '" + field + "' must be numeric");
    return j[field].get<double>();
}

int opt_int(const json& j, const char* field, int def, const std::string& ctx) {
    if (!j.contains(field)) return def;
    if (!j[field].is_number_integer())
        throw InputError(ctx + ": field '" + field + "' must be an integer");
    return j[field].get<int>();
}

} // namespace

std::vector<Bond> parse_bonds_json(const std::string& text) {
    json root;
    try {
        root = json::parse(text);
    } catch (const json::exception& e) {
        throw InputError(std::string("malformed JSON: ") + e.what());
    }
    if (!root.is_object() || !root.contains("bonds") || !root["bonds"].is_array())
        throw InputError("bonds file must be a JSON object with a 'bonds' array");

    std::vector<Bond> out;
    std::set<std::string> seen_ids;
    size_t idx = 0;
    for (const auto& jb : root["bonds"]) {
        std::string ctx = "bonds[" + std::to_string(idx) + "]";
        if (!jb.is_object()) throw InputError(ctx + ": each bond must be an object");
        Bond b;
        if (!jb.contains("id") || !jb["id"].is_string())
            throw InputError(ctx + ": missing or non-string required field 'id'");
        b.id = jb["id"].get<std::string>();
        if (!seen_ids.insert(b.id).second)
            throw InputError(ctx + ": duplicate bond id '" + b.id + "'");
        b.issue_date = req_date(jb, "issue_date", ctx);
        b.maturity_date = req_date(jb, "maturity_date", ctx);
        b.coupon_rate = req_number(jb, "coupon_rate", ctx);
        b.frequency = opt_int(jb, "frequency", 2, ctx);
        if (jb.contains("day_count")) {
            if (!jb["day_count"].is_string())
                throw InputError(ctx + ": 'day_count' must be a string");
            try {
                b.day_count = day_count_from_string(jb["day_count"].get<std::string>());
            } catch (const DateError& e) {
                throw InputError(ctx + ": " + e.what());
            }
        }
        if (jb.contains("bdc")) {
            if (!jb["bdc"].is_string())
                throw InputError(ctx + ": 'bdc' must be a string");
            try {
                b.bdc = bdc_from_string(jb["bdc"].get<std::string>());
            } catch (const DateError& e) {
                throw InputError(ctx + ": " + e.what());
            }
        }
        if (jb.contains("calendar")) {
            const auto& jc = jb["calendar"];
            if (!jc.is_object()) throw InputError(ctx + ": 'calendar' must be an object");
            std::string name = jc.value("name", std::string("custom"));
            Calendar cal(name);
            if (jc.contains("holidays")) {
                if (!jc["holidays"].is_array())
                    throw InputError(ctx + ": calendar.holidays must be an array");
                for (const auto& h : jc["holidays"]) {
                    if (!h.is_string()) throw InputError(ctx + ": holiday must be a string date");
                    try {
                        cal.add_holiday(Date::from_string(h.get<std::string>()));
                    } catch (const DateError& e) {
                        throw InputError(ctx + ": invalid holiday: " + e.what());
                    }
                }
            }
            b.calendar = cal;
        }
        b.face_value = opt_number(jb, "face_value", 100.0, ctx);
        b.redemption_pct = opt_number(jb, "redemption_pct", 100.0, ctx);
        if (jb.contains("end_of_month")) {
            if (!jb["end_of_month"].is_boolean())
                throw InputError(ctx + ": 'end_of_month' must be boolean");
            b.end_of_month = jb["end_of_month"].get<bool>();
        }
        try {
            b.validate();
        } catch (const BondError& e) {
            throw InputError(ctx + ": " + e.what());
        }
        out.push_back(std::move(b));
        ++idx;
    }
    return out;
}

std::shared_ptr<const YieldCurve> parse_curve_json(const std::string& text, uint64_t version) {
    json root;
    try {
        root = json::parse(text);
    } catch (const json::exception& e) {
        throw InputError(std::string("malformed curve JSON: ") + e.what());
    }
    if (!root.is_object())
        throw InputError("curve file must be a JSON object");
    Date ref = req_date(root, "reference_date", "curve");
    if (!root.contains("pillars") || !root["pillars"].is_array())
        throw InputError("curve: missing required array 'pillars'");
    std::vector<CurvePillar> pillars;
    size_t idx = 0;
    for (const auto& jp : root["pillars"]) {
        std::string ctx = "curve.pillars[" + std::to_string(idx) + "]";
        if (!jp.is_object()) throw InputError(ctx + ": pillar must be an object");
        CurvePillar p;
        p.date = req_date(jp, "date", ctx);
        p.zero_rate_cc = req_number(jp, "rate", ctx);
        pillars.push_back(p);
        ++idx;
    }
    try {
        return std::make_shared<const YieldCurve>(ref, std::move(pillars), version);
    } catch (const CurveError& e) {
        throw InputError(std::string("curve: ") + e.what());
    }
}

std::string results_to_json(const BatchSummary& summary, const Date& settlement) {
    std::string out;
    out.reserve(summary.results.size() * 160);
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "{\n  \"settlement\": \"%s\",\n  \"succeeded\": %zu,\n  \"failed\": %zu,\n"
                  "  \"cache_hits\": %llu,\n  \"cache_misses\": %llu,\n  \"results\": [\n",
                  settlement.to_string().c_str(), summary.succeeded, summary.failed,
                  static_cast<unsigned long long>(summary.cache_hits),
                  static_cast<unsigned long long>(summary.cache_misses));
    out += buf;
    for (size_t i = 0; i < summary.results.size(); ++i) {
        const auto& r = summary.results[i];
        if (r.ok) {
            std::snprintf(buf, sizeof(buf),
                          "    {\"id\": \"%s\", \"dirty\": %.10f, \"clean\": %.10f, "
                          "\"accrued\": %.10f}",
                          r.id.c_str(), r.dirty, r.clean, r.accrued);
        } else {
            // Minimal JSON string escaping for the error message.
            std::string esc;
            for (char c : r.error) {
                if (c == '"' || c == '\\') esc += '\\';
                if (c != '\n' && c != '\r') esc += c;
            }
            std::snprintf(buf, sizeof(buf),
                          "    {\"id\": \"%s\", \"error\": \"%s\"}", r.id.c_str(), esc.c_str());
        }
        out += buf;
        out += (i + 1 < summary.results.size()) ? ",\n" : "\n";
    }
    out += "  ]\n}\n";
    return out;
}

} // namespace bondcore
