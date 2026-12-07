#include "unity.h"

#include "berry_http_logic.h"

#include <map>
#include <string>
#include <vector>

using berry_http_logic::allow_header_for;
using berry_http_logic::canonical_http_methods;
using berry_http_logic::method_may_have_body;
using berry_http_logic::is_body_too_large;
using berry_http_logic::is_core_port_conflict;
using berry_http_logic::is_header_bytes_exceeded;
using berry_http_logic::is_header_count_exceeded;
using berry_http_logic::is_listen_heap_insufficient;
using berry_http_logic::is_middleware_kind;
using berry_http_logic::is_route_limit_exceeded;
using berry_http_logic::is_url_too_long;
using berry_http_logic::is_valid_port;
using berry_http_logic::match_route_pattern;
using berry_http_logic::match_use_prefix;
using berry_http_logic::parse_path_query;
using berry_http_logic::parse_query_map;
using berry_http_logic::reason_phrase;
using berry_http_logic::route_matches_method;
using berry_http_logic::split_segments;
using berry_http_logic::to_lower;
using berry_http_logic::url_decode;

void setUp(void) {}
void tearDown(void) {}

static void test_parse_path_query_splits_path_and_query(void)
{
    std::string path;
    std::string query;
    TEST_ASSERT_TRUE(parse_path_query("/chat/send?room=a&x=1", path, query));
    TEST_ASSERT_EQUAL_STRING("/chat/send", path.c_str());
    TEST_ASSERT_EQUAL_STRING("room=a&x=1", query.c_str());
}

static void test_parse_path_query_defaults_empty_path_to_root(void)
{
    std::string path;
    std::string query;
    TEST_ASSERT_TRUE(parse_path_query("", path, query));
    TEST_ASSERT_EQUAL_STRING("/", path.c_str());
    TEST_ASSERT_EQUAL_STRING("", query.c_str());
}

static void test_parse_query_map_decodes_and_keeps_first_value(void)
{
    std::map<std::string, std::string> out;
    parse_query_map("a=1&b=hello+world&b=second&c=%2Ftmp", out);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<unsigned>(out.size()));
    TEST_ASSERT_EQUAL_STRING("1", out["a"].c_str());
    TEST_ASSERT_EQUAL_STRING("hello world", out["b"].c_str());
    TEST_ASSERT_EQUAL_STRING("/tmp", out["c"].c_str());
}

static void test_url_decode_decodes_percent_and_plus(void)
{
    TEST_ASSERT_EQUAL_STRING("hello world", url_decode("hello+world", true).c_str());
    TEST_ASSERT_EQUAL_STRING("hello+world", url_decode("hello+world", false).c_str());
    TEST_ASSERT_EQUAL_STRING("/a b", url_decode("%2Fa+b", true).c_str());
    TEST_ASSERT_EQUAL_STRING("%zz", url_decode("%zz", true).c_str());
}

static void test_match_route_pattern_extracts_params(void)
{
    std::map<std::string, std::string> params;
    TEST_ASSERT_TRUE(match_route_pattern("/chat/:room/msg/:id", "/chat/main/msg/42", params));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<unsigned>(params.size()));
    TEST_ASSERT_EQUAL_STRING("main", params["room"].c_str());
    TEST_ASSERT_EQUAL_STRING("42", params["id"].c_str());
}

static void test_match_route_pattern_rejects_segment_mismatch(void)
{
    std::map<std::string, std::string> params;
    TEST_ASSERT_FALSE(match_route_pattern("/chat/:room", "/chat/main/extra", params));
    TEST_ASSERT_FALSE(match_route_pattern("/chat/:room", "/other/main", params));
}

static void test_match_use_prefix_matches_root_and_param_prefix(void)
{
    TEST_ASSERT_TRUE(match_use_prefix("/", "/anything/here"));
    TEST_ASSERT_TRUE(match_use_prefix("/api", "/api"));
    TEST_ASSERT_TRUE(match_use_prefix("/api", "/api/users/1"));
    TEST_ASSERT_TRUE(match_use_prefix("/api/:v", "/api/v1/users"));
    TEST_ASSERT_FALSE(match_use_prefix("/api", "/apix"));
    TEST_ASSERT_FALSE(match_use_prefix("/api/users", "/api"));
}

static void test_allow_header_for_uses_canonical_order(void)
{
    std::vector<std::string> methods = {"DELETE", "GET", "POST", "OPTIONS"};
    TEST_ASSERT_EQUAL_STRING("GET, POST, DELETE, OPTIONS", allow_header_for(methods).c_str());
}

static void test_allow_header_for_edge_cases(void)
{
    std::vector<std::string> empty;
    TEST_ASSERT_EQUAL_STRING("", allow_header_for(empty).c_str());

    // Unknown kinds are ignored; duplicates do not repeat.
    std::vector<std::string> mixed = {"GET", "FOO", "GET", "ALL", "HEAD"};
    TEST_ASSERT_EQUAL_STRING("GET, HEAD", allow_header_for(mixed).c_str());
}

static void test_split_and_lower_helpers(void)
{
    auto segs = split_segments("/a//b/c/");
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<unsigned>(segs.size()));
    TEST_ASSERT_EQUAL_STRING("a", segs[0].c_str());
    TEST_ASSERT_EQUAL_STRING("b", segs[1].c_str());
    TEST_ASSERT_EQUAL_STRING("c", segs[2].c_str());
    TEST_ASSERT_EQUAL_STRING("content-type", to_lower("Content-Type").c_str());
}

static void test_reason_phrase_known_and_default(void)
{
    TEST_ASSERT_EQUAL_STRING("OK", reason_phrase(200));
    TEST_ASSERT_EQUAL_STRING("Created", reason_phrase(201));
    TEST_ASSERT_EQUAL_STRING("No Content", reason_phrase(204));
    TEST_ASSERT_EQUAL_STRING("Bad Request", reason_phrase(400));
    TEST_ASSERT_EQUAL_STRING("Not Found", reason_phrase(404));
    TEST_ASSERT_EQUAL_STRING("Method Not Allowed", reason_phrase(405));
    TEST_ASSERT_EQUAL_STRING("Payload Too Large", reason_phrase(413));
    TEST_ASSERT_EQUAL_STRING("URI Too Long", reason_phrase(414));
    TEST_ASSERT_EQUAL_STRING("Request Header Fields Too Large", reason_phrase(431));
    TEST_ASSERT_EQUAL_STRING("Internal Server Error", reason_phrase(500));
    TEST_ASSERT_EQUAL_STRING("Service Unavailable", reason_phrase(503));
    TEST_ASSERT_EQUAL_STRING("Gateway Timeout", reason_phrase(504));
    TEST_ASSERT_EQUAL_STRING("Status", reason_phrase(418));
}

static void test_parse_path_query_rejects_null(void)
{
    std::string path = "keep";
    std::string query = "keep";
    TEST_ASSERT_FALSE(parse_path_query(nullptr, path, query));
}

static void test_parse_query_map_handles_flags_empty_values_and_empty_keys(void)
{
    std::map<std::string, std::string> out;
    parse_query_map("a=1&flag&empty=&=ignored", out);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<unsigned>(out.size()));
    TEST_ASSERT_EQUAL_STRING("1", out["a"].c_str());
    TEST_ASSERT_EQUAL_STRING("", out["flag"].c_str());
    TEST_ASSERT_EQUAL_STRING("", out["empty"].c_str());
    TEST_ASSERT_TRUE(out.find("") == out.end());
}

static void test_url_decode_preserves_truncated_percent_escape(void)
{
    TEST_ASSERT_EQUAL_STRING("%2", url_decode("%2", true).c_str());
    TEST_ASSERT_EQUAL_STRING("ok%z", url_decode("ok%z", true).c_str());
}

static void test_match_route_pattern_rejects_empty_param_name(void)
{
    std::map<std::string, std::string> params;
    TEST_ASSERT_FALSE(match_route_pattern("/chat/:", "/chat/main", params));
}

static void test_port_validation_and_core_conflict(void)
{
    TEST_ASSERT_FALSE(is_valid_port(0));
    TEST_ASSERT_FALSE(is_valid_port(-1));
    TEST_ASSERT_FALSE(is_valid_port(65536));
    TEST_ASSERT_TRUE(is_valid_port(1));
    TEST_ASSERT_TRUE(is_valid_port(80));
    TEST_ASSERT_TRUE(is_valid_port(65535));

    TEST_ASSERT_TRUE(is_core_port_conflict(80));
    TEST_ASSERT_FALSE(is_core_port_conflict(8080));
    TEST_ASSERT_FALSE(is_core_port_conflict(0));
}

static void test_request_limit_predicates_match_contract(void)
{
    TEST_ASSERT_FALSE(is_url_too_long(berry_http_logic::MAX_URL_LEN));
    TEST_ASSERT_TRUE(is_url_too_long(berry_http_logic::MAX_URL_LEN + 1));

    TEST_ASSERT_FALSE(is_header_count_exceeded(berry_http_logic::MAX_HEADER_COUNT - 1));
    TEST_ASSERT_TRUE(is_header_count_exceeded(berry_http_logic::MAX_HEADER_COUNT));

    TEST_ASSERT_FALSE(is_header_bytes_exceeded(berry_http_logic::MAX_TOTAL_HEADER_BYTES));
    TEST_ASSERT_TRUE(is_header_bytes_exceeded(berry_http_logic::MAX_TOTAL_HEADER_BYTES + 1));

    TEST_ASSERT_FALSE(is_body_too_large(berry_http_logic::MAX_BODY_BYTES));
    TEST_ASSERT_TRUE(is_body_too_large(berry_http_logic::MAX_BODY_BYTES + 1));

    TEST_ASSERT_FALSE(is_route_limit_exceeded(berry_http_logic::MAX_ROUTES - 1));
    TEST_ASSERT_TRUE(is_route_limit_exceeded(berry_http_logic::MAX_ROUTES));
}

static void test_listen_heap_preflight_predicate(void)
{
    TEST_ASSERT_FALSE(is_listen_heap_insufficient(berry_http_logic::R24_LISTEN_MIN_FREE_8BIT,
                                                  berry_http_logic::R24_LISTEN_MIN_LARGEST_8BIT));
    TEST_ASSERT_TRUE(is_listen_heap_insufficient(berry_http_logic::R24_LISTEN_MIN_FREE_8BIT - 1,
                                                 berry_http_logic::R24_LISTEN_MIN_LARGEST_8BIT));
    TEST_ASSERT_TRUE(is_listen_heap_insufficient(berry_http_logic::R24_LISTEN_MIN_FREE_8BIT,
                                                 berry_http_logic::R24_LISTEN_MIN_LARGEST_8BIT - 1));

    // Custom thresholds (Kconfig-tunable at runtime): allow tighter boots when explicitly configured.
    TEST_ASSERT_FALSE(is_listen_heap_insufficient(16384, 8192, 16384, 8192));
    TEST_ASSERT_TRUE(is_listen_heap_insufficient(16383, 8192, 16384, 8192));
    TEST_ASSERT_TRUE(is_listen_heap_insufficient(16384, 8191, 16384, 8192));
    TEST_ASSERT_FALSE(is_listen_heap_insufficient(13476, 7168, 8192, 4096));
}

static void test_r24_contract_constants(void)
{
    TEST_ASSERT_EQUAL_UINT32(512, static_cast<unsigned>(berry_http_logic::MAX_URL_LEN));
    TEST_ASSERT_EQUAL_UINT32(16, static_cast<unsigned>(berry_http_logic::MAX_HEADER_COUNT));
    TEST_ASSERT_EQUAL_UINT32(4096, static_cast<unsigned>(berry_http_logic::MAX_TOTAL_HEADER_BYTES));
    TEST_ASSERT_EQUAL_UINT32(4096, static_cast<unsigned>(berry_http_logic::MAX_BODY_BYTES));
    TEST_ASSERT_EQUAL_UINT32(16, static_cast<unsigned>(berry_http_logic::MAX_ROUTES));
    TEST_ASSERT_EQUAL_UINT32(80, static_cast<unsigned>(berry_http_logic::CORE_HTTP_PORT));
    TEST_ASSERT_EQUAL_INT(5000, berry_http_logic::DEFAULT_TIMEOUT_MS);
    TEST_ASSERT_EQUAL_UINT32(4096, static_cast<unsigned>(berry_http_logic::R24_HTTPD_STACK_SIZE));
    TEST_ASSERT_EQUAL_UINT32(6144, static_cast<unsigned>(berry_http_logic::R24_DISPATCH_STACK_SIZE));
    TEST_ASSERT_EQUAL_UINT32(40960, static_cast<unsigned>(berry_http_logic::R24_LISTEN_MIN_FREE_8BIT));
    TEST_ASSERT_EQUAL_UINT32(32768, static_cast<unsigned>(berry_http_logic::R24_LISTEN_MIN_LARGEST_8BIT));
}

static void test_route_kind_method_matching(void)
{
    TEST_ASSERT_TRUE(route_matches_method("ALL", "GET"));
    TEST_ASSERT_TRUE(route_matches_method("ALL", "POST"));
    TEST_ASSERT_TRUE(route_matches_method("ALL", "OPTIONS"));
    TEST_ASSERT_TRUE(route_matches_method("GET", "GET"));
    TEST_ASSERT_FALSE(route_matches_method("GET", "POST"));
    TEST_ASSERT_FALSE(route_matches_method("USE", "GET"));

    TEST_ASSERT_TRUE(is_middleware_kind("USE"));
    TEST_ASSERT_FALSE(is_middleware_kind("ALL"));
    TEST_ASSERT_FALSE(is_middleware_kind("GET"));

    const auto &methods = canonical_http_methods();
    TEST_ASSERT_EQUAL_UINT32(7, static_cast<unsigned>(methods.size()));
    TEST_ASSERT_EQUAL_STRING("GET", methods[0].c_str());
    TEST_ASSERT_EQUAL_STRING("HEAD", methods[1].c_str());
    TEST_ASSERT_EQUAL_STRING("OPTIONS", methods[6].c_str());
}

static void test_method_may_have_body_contract(void)
{
    TEST_ASSERT_TRUE(method_may_have_body("POST"));
    TEST_ASSERT_TRUE(method_may_have_body("PUT"));
    TEST_ASSERT_TRUE(method_may_have_body("PATCH"));
    TEST_ASSERT_TRUE(method_may_have_body("DELETE"));
    TEST_ASSERT_FALSE(method_may_have_body("GET"));
    TEST_ASSERT_FALSE(method_may_have_body("HEAD"));
    TEST_ASSERT_FALSE(method_may_have_body("OPTIONS"));
}

static void test_parse_query_map_value_may_contain_equals(void)
{
    std::map<std::string, std::string> out;
    parse_query_map("token=abc=def==&plain=ok", out);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<unsigned>(out.size()));
    TEST_ASSERT_EQUAL_STRING("abc=def==", out["token"].c_str());
    TEST_ASSERT_EQUAL_STRING("ok", out["plain"].c_str());
}

static void test_match_route_pattern_root_and_no_params(void)
{
    std::map<std::string, std::string> params;
    TEST_ASSERT_TRUE(match_route_pattern("/", "/", params));
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<unsigned>(params.size()));
    TEST_ASSERT_TRUE(match_route_pattern("/health", "/health", params));
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<unsigned>(params.size()));
}

static void test_split_and_prefix_edge_cases(void)
{
    auto root = split_segments("/");
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<unsigned>(root.size()));
    auto empty = split_segments("");
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<unsigned>(empty.size()));

    TEST_ASSERT_TRUE(match_use_prefix("", "/anything"));
    TEST_ASSERT_TRUE(match_use_prefix("/", "/"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_path_query_splits_path_and_query);
    RUN_TEST(test_parse_path_query_defaults_empty_path_to_root);
    RUN_TEST(test_parse_query_map_decodes_and_keeps_first_value);
    RUN_TEST(test_url_decode_decodes_percent_and_plus);
    RUN_TEST(test_match_route_pattern_extracts_params);
    RUN_TEST(test_match_route_pattern_rejects_segment_mismatch);
    RUN_TEST(test_match_use_prefix_matches_root_and_param_prefix);
    RUN_TEST(test_allow_header_for_uses_canonical_order);
    RUN_TEST(test_allow_header_for_edge_cases);
    RUN_TEST(test_split_and_lower_helpers);
    RUN_TEST(test_reason_phrase_known_and_default);
    RUN_TEST(test_parse_path_query_rejects_null);
    RUN_TEST(test_parse_query_map_handles_flags_empty_values_and_empty_keys);
    RUN_TEST(test_url_decode_preserves_truncated_percent_escape);
    RUN_TEST(test_match_route_pattern_rejects_empty_param_name);
    RUN_TEST(test_port_validation_and_core_conflict);
    RUN_TEST(test_request_limit_predicates_match_contract);
    RUN_TEST(test_listen_heap_preflight_predicate);
    RUN_TEST(test_r24_contract_constants);
    RUN_TEST(test_route_kind_method_matching);
    RUN_TEST(test_method_may_have_body_contract);
    RUN_TEST(test_parse_query_map_value_may_contain_equals);
    RUN_TEST(test_match_route_pattern_root_and_no_params);
    RUN_TEST(test_split_and_prefix_edge_cases);
    return UNITY_END();
}
