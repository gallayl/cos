#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace berry_http_logic
{

inline constexpr size_t MAX_URL_LEN = 512;
inline constexpr size_t MAX_HEADER_COUNT = 16;
inline constexpr size_t MAX_TOTAL_HEADER_BYTES = 4096;
inline constexpr size_t MAX_BODY_BYTES = 4096;
inline constexpr size_t MAX_ROUTES = 16;
inline constexpr uint16_t CORE_HTTP_PORT = 80;
inline constexpr int DEFAULT_TIMEOUT_MS = 5000;
inline constexpr size_t R24_HTTPD_STACK_SIZE = 4096;
inline constexpr size_t R24_DISPATCH_STACK_SIZE = 6144;
inline constexpr size_t R24_LISTEN_MIN_FREE_8BIT = 40960;
inline constexpr size_t R24_LISTEN_MIN_LARGEST_8BIT = 32768;

inline bool is_valid_port(int port)
{
    return port > 0 && port <= 65535;
}

inline bool is_core_port_conflict(int port)
{
    return is_valid_port(port) && static_cast<uint16_t>(port) == CORE_HTTP_PORT;
}

inline bool is_url_too_long(size_t len)
{
    return len > MAX_URL_LEN;
}

inline bool is_header_count_exceeded(size_t count)
{
    return count >= MAX_HEADER_COUNT;
}

inline bool is_header_bytes_exceeded(size_t total)
{
    return total > MAX_TOTAL_HEADER_BYTES;
}

inline bool is_body_too_large(size_t len)
{
    return len > MAX_BODY_BYTES;
}

inline bool is_route_limit_exceeded(size_t count)
{
    return count >= MAX_ROUTES;
}

inline bool is_listen_heap_insufficient(size_t free_8bit, size_t largest_8bit,
                                        size_t min_free_8bit = R24_LISTEN_MIN_FREE_8BIT,
                                        size_t min_largest_8bit = R24_LISTEN_MIN_LARGEST_8BIT)
{
    return free_8bit < min_free_8bit || largest_8bit < min_largest_8bit;
}

inline std::string to_lower(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline int hexval(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + c - 'a';
    if (c >= 'A' && c <= 'F')
        return 10 + c - 'A';
    return -1;
}

inline std::string url_decode(const std::string &in, bool plus_space)
{
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (in[i] == '%' && i + 2 < in.size())
        {
            int h = hexval(in[i + 1]);
            int l = hexval(in[i + 2]);
            if (h >= 0 && l >= 0)
            {
                out.push_back(static_cast<char>((h << 4) | l));
                i += 2;
                continue;
            }
        }
        out.push_back((plus_space && in[i] == '+') ? ' ' : in[i]);
    }
    return out;
}

inline bool parse_path_query(const char *uri, std::string &path, std::string &query)
{
    if (uri == nullptr)
        return false;
    const char *q = std::strchr(uri, '?');
    if (q == nullptr)
    {
        path = uri;
        query.clear();
    }
    else
    {
        path.assign(uri, static_cast<size_t>(q - uri));
        query.assign(q + 1);
    }
    if (path.empty())
        path = "/";
    return true;
}

inline void parse_query_map(const std::string &q, std::map<std::string, std::string> &out)
{
    out.clear();
    size_t i = 0;
    while (i <= q.size())
    {
        size_t amp = q.find('&', i);
        if (amp == std::string::npos)
            amp = q.size();
        size_t eq = q.find('=', i);
        if (eq == std::string::npos || eq > amp)
            eq = amp;
        std::string k = q.substr(i, eq - i);
        std::string v = (eq < amp) ? q.substr(eq + 1, amp - eq - 1) : std::string();
        std::string dk = url_decode(k, true);
        std::string dv = url_decode(v, true);
        if (!dk.empty() && out.find(dk) == out.end())
            out[dk] = dv;
        if (amp == q.size())
            break;
        i = amp + 1;
    }
}

inline std::vector<std::string> split_segments(const std::string &p)
{
    std::vector<std::string> segs;
    size_t i = 0;
    while (i <= p.size())
    {
        size_t j = p.find('/', i);
        if (j == std::string::npos)
            j = p.size();
        if (j > i)
            segs.push_back(p.substr(i, j - i));
        if (j == p.size())
            break;
        i = j + 1;
    }
    return segs;
}

inline bool match_route_pattern(const std::string &pattern, const std::string &path,
                                std::map<std::string, std::string> &params)
{
    params.clear();
    auto a = split_segments(pattern);
    auto b = split_segments(path);
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (!a[i].empty() && a[i][0] == ':')
        {
            std::string name = a[i].substr(1);
            if (name.empty())
                return false;
            params[name] = b[i];
        }
        else if (a[i] != b[i])
        {
            return false;
        }
    }
    return true;
}

inline bool match_use_prefix(const std::string &pattern, const std::string &path)
{
    if (pattern == "/" || pattern.empty())
        return true;
    auto a = split_segments(pattern);
    auto b = split_segments(path);
    if (a.size() > b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (!a[i].empty() && a[i][0] == ':')
            continue;
        if (a[i] != b[i])
            return false;
    }
    return true;
}

inline const std::vector<std::string> &canonical_http_methods()
{
    static const std::vector<std::string> methods = {"GET", "HEAD", "POST", "PUT", "DELETE", "PATCH", "OPTIONS"};
    return methods;
}

inline bool is_middleware_kind(const std::string &kind)
{
    return kind == "USE";
}

inline bool route_matches_method(const std::string &kind, const std::string &method)
{
    return kind == "ALL" || kind == method;
}

inline bool method_may_have_body(const std::string &method)
{
    return method == "POST" || method == "PUT" || method == "PATCH" || method == "DELETE";
}

inline std::string allow_header_for(const std::vector<std::string> &methods)
{
    std::string out;
    for (const auto &m : canonical_http_methods())
    {
        if (std::find(methods.begin(), methods.end(), m) != methods.end())
        {
            if (!out.empty())
                out += ", ";
            out += m;
        }
    }
    return out;
}

inline const char *reason_phrase(int status)
{
    switch (status)
    {
    case 200:
        return "OK";
    case 201:
        return "Created";
    case 204:
        return "No Content";
    case 400:
        return "Bad Request";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 413:
        return "Payload Too Large";
    case 414:
        return "URI Too Long";
    case 431:
        return "Request Header Fields Too Large";
    case 500:
        return "Internal Server Error";
    case 503:
        return "Service Unavailable";
    case 504:
        return "Gateway Timeout";
    default:
        return "Status";
    }
}

} // namespace berry_http_logic
