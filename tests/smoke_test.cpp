// Smoke tests for fwpe. Run from the repository root (ctest does this).
#include "tinytest.h"

#include "config.h"
#include "globals.h"
#include "matcher.h"
#include "packet_io.h"
#include "rule_parser.h"

TT_TEST(sample_policy_loads)
{
    ParseResult pr;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK(policy_load("samples/policy.txt", &pr) > 0);
    TT_CHECK_EQ(pr.errors, 0);
    TT_CHECK_EQ(pr.includes, 1);
}

TT_TEST(admin_ssh_is_allowed_and_unknown_traffic_is_denied)
{
    Packet p;
    Decision d;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK(policy_load("samples/policy.txt", nullptr) > 0);

    TT_CHECK(packet_make(&p, FW_PROTO_TCP, "10.10.1.5", 51000, "192.168.10.20", 22, 320));
    TT_CHECK(evaluate_packet(&p, &d) == 1);
    TT_CHECK_EQ(d.action, (int)ACT_ALLOW);

    TT_CHECK(packet_make(&p, FW_PROTO_TCP, "172.16.0.9", 40000, "192.168.99.1", 9999, 100));
    TT_CHECK(evaluate_packet(&p, &d) == 0);
    TT_CHECK_EQ(d.action, (int)ACT_DENY);
}

int main()
{
    return tt_run_all();
}
