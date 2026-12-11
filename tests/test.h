// Minimal test framework (no dependencies).
#pragma once
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

struct TestCase { const char* name; std::function<void()> fn; };
inline std::vector<TestCase>& testRegistry() { static std::vector<TestCase> r; return r; }
inline int& testFailures() { static int f = 0; return f; }
struct TestReg { TestReg(const char* n, std::function<void()> f) { testRegistry().push_back({n, std::move(f)}); } };

#define TEST(name) static void test_##name(); static TestReg reg_##name(#name, test_##name); static void test_##name()
#define CHECK(cond) do { if (!(cond)) { std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++testFailures(); } } while (0)
