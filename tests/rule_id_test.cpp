// S1 tests: stable rule ID and file in decisions and the audit log.
// Run from the repository root (ctest does this).
#include "tinytest.h"

#include "config.h"
#include "globals.h"
#include "logger.h"
#include "matcher.h"
#include "packet_io.h"
#include "rule_parser.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

static const char* LOG_PATH = "rule_id_test.log";

static void setup(int cache, bool logMatches)
{
    std::remove(LOG_PATH);
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK(config_set("log.file", LOG_PATH) != 0);
    TT_CHECK(config_set("log.matches", logMatches ? "yes" : "no") != 0);
    TT_CHECK(config_set("cache.entries", cache ? "4096" : "0") != 0);
    TT_CHECK(config_apply());
    TT_CHECK(policy_load("samples/policy.txt", nullptr) > 0);
}

static std::vector<std::string> read_log()
{
    std::vector<std::string> lines;
    std::string l;
    log_close();
    std::ifstream f(LOG_PATH);
    while (std::getline(f, l)) {
        lines.push_back(l);
    }
    return lines;
}

static bool contains(const std::string& s, const char* part)
{
    return s.find(part) != std::string::npos;
}

static Packet mk(const char* src, int sport, const char* dst, int dport)
{
    Packet p;
    TT_CHECK(packet_make(&p, FW_PROTO_TCP, src, sport, dst, dport, 100));
    return p;
}

TT_TEST(admin_ssh_has_line_and_file)
{
    Decision d;
    Packet p = mk("10.10.1.5", 51000, "192.168.10.20", 22);
    setup(0, false);
    TT_CHECK(evaluate_packet(&p, &d) == 1);
    TT_CHECK_EQ(d.action, (int)ACT_ALLOW);
    TT_CHECK_EQ(d.rule_id, 13);
    TT_CHECK_STR(std::string(d.file), "samples/policy.txt");
    log_close();
}

TT_TEST(included_rule_reports_include_file)
{
    Decision d;
    Packet p = mk("203.0.113.5", 40000, "192.168.20.12", 443);
    setup(0, false);
    TT_CHECK(evaluate_packet(&p, &d) == 1);
    TT_CHECK_EQ(d.rule_id, 2);
    TT_CHECK_STR(std::string(d.file), "samples/partners.txt");
    log_close();
}

TT_TEST(default_action_has_minus_one)
{
    Decision d;
    Packet p = mk("172.16.0.9", 40000, "192.168.99.1", 9999);
    setup(0, true);
    TT_CHECK(evaluate_packet(&p, &d) == 0);
    TT_CHECK_EQ(d.action, (int)ACT_DENY);
    TT_CHECK_EQ(d.rule, -1);
    TT_CHECK_EQ(d.rule_id, -1);
    TT_CHECK_STR(std::string(d.file), "samples/policy.txt");
    std::vector<std::string> l = read_log();
    TT_CHECK_EQ((int)l.size(), 1);
    if (!l.empty()) {
        TT_CHECK(contains(l[0], "rule_id=-1 file=samples/policy.txt"));
    }
}

TT_TEST(audit_line_miss_then_cached_hit)
{
    Decision d;
    Packet p = mk("10.10.1.5", 51000, "192.168.10.20", 22);
    setup(1, true);
    TT_CHECK(evaluate_packet(&p, &d) == 1);
    TT_CHECK(evaluate_packet(&p, &d) == 1);
    TT_CHECK_EQ(d.cached, 1);
    TT_CHECK_EQ(d.rule_id, 13);
    TT_CHECK_STR(std::string(d.file), "samples/policy.txt");
    std::vector<std::string> l = read_log();
    int n = 0;
    bool cachedSeen = false;
    for (const std::string& s : l) {
        if (!contains(s, "decision=")) {
            continue;
        }
        n++;
        TT_CHECK(contains(s, "/admin-ssh rule_id=13 file=samples/policy.txt"));
        if (contains(s, "decision=allow(cached)")) {
            cachedSeen = true;
        }
    }
    TT_CHECK_EQ(n, 2);
    TT_CHECK(cachedSeen);
}

TT_TEST(log_only_rule_line_carries_its_id)
{
    Decision d;
    Packet p = mk("10.99.9.9", 50000, "192.168.20.99", 3389);
    setup(1, true);
    TT_CHECK(evaluate_packet(&p, &d) == 0);
    TT_CHECK_EQ(d.rule_id, -1);
    std::vector<std::string> l = read_log();
    bool logSeen = false;
    bool defaultSeen = false;
    for (const std::string& s : l) {
        if (contains(s, "decision=log ") && contains(s, "/rdp-watch rule_id=28 file=samples/policy.txt")) {
            logSeen = true;
        }
        if (contains(s, "decision=deny ") && contains(s, "rule=default rule_id=-1 file=samples/policy.txt")) {
            defaultSeen = true;
        }
    }
    TT_CHECK(logSeen);
    TT_CHECK(defaultSeen);
}

TT_TEST(equal_prio_rules_keep_load_order)
{
    int i;
    const int wantLine[] = { 7, 8, 9, 10, 1, 2 };
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK(policy_load("tests/data/tie.txt", nullptr) == 6);
    TT_CHECK_EQ(g_ruleCount, 6);
    for (i = 0; i < g_ruleCount && i < 6; i++) {
        TT_CHECK_EQ(g_rules[i].line, wantLine[i]);
    }
    TT_CHECK_STR(std::string(g_rules[3].file), "tests/data/tie.txt");
    TT_CHECK_STR(std::string(g_rules[4].file), "tests/data/tie_inc.txt");
}

TT_TEST(startup_nonstrict_keeps_good_rules)
{
    ParseResult pr;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(g_config.strict_parse, 0);
    TT_CHECK_EQ(policy_load("tests/data/bad_rule.txt", &pr), 3);
    TT_CHECK_EQ(pr.errors, 1);
}

int main()
{
    int failed = tt_run_all();
    log_close();
    std::remove(LOG_PATH);
    return failed;
}
