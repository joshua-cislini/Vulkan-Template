/**
 * @file test_framework.hpp
 * @brief Minimal, dependency-free C++23 unit test helpers (modeled after C-Template).
 *
 * Each `tests/test_<name>.cpp` file is built into its own executable by
 * `make test` and linked against all `src/` modules except `src/main.cpp`.
 * A non-zero exit code marks the test suite as failed.
 *
 * Example:
 * @code
 * #include "test_framework.hpp"
 *
 * static void testAddition() {
 *     CHECK(1 + 1 == 2);
 *     CHECK_EQ(4, 2 * 2);
 *     CHECK_NE(5, 2 * 2);
 * }
 *
 * int main() {
 *     RUN_TEST(testAddition);
 *     return TEST_REPORT();
 * }
 * @endcode
 *
 * Swap it for Catch2, doctest, or GoogleTest whenever your project outgrows it.
 */
#pragma once

#include <exception>
#include <format>
#include <iostream>
#include <string>
#include <string_view>
#include <type_traits>

inline int tfChecksRun = 0;
inline int tfChecksFailed = 0;
inline int tfTestsRun = 0;
inline int tfTestsFailed = 0;

/** Formats arbitrary values safely for diagnostic failure messages. */
template <typename T> inline std::string tfFormatValue(const T &value) {
	using Decayed = std::decay_t<T>;
	if constexpr(std::is_enum_v<Decayed>) {
		return std::format("{}", static_cast<std::underlying_type_t<Decayed>>(value));
	} else if constexpr(std::is_default_constructible_v<std::formatter<Decayed, char>>) {
		return std::format("{}", value);
	} else if constexpr(std::is_pointer_v<Decayed>) {
		return std::format("{}", static_cast<const void *>(value));
	} else {
		return "<value>";
	}
}

#define TF_FAIL_(...)                                                                              \
	do {                                                                                           \
		++tfChecksFailed;                                                                          \
		std::cout << std::format("  {}:{}: ", __FILE__, __LINE__) << std::format(__VA_ARGS__)      \
				  << '\n';                                                                         \
	} while(0)

/** Fails the current test if @p cond is false (the test keeps running). */
#define CHECK(cond)                                                                                \
	do {                                                                                           \
		++tfChecksRun;                                                                             \
		if(!(cond)) {                                                                              \
			TF_FAIL_("CHECK({}) failed", #cond);                                                   \
		}                                                                                          \
	} while(0)

/** Compares two expressions for equality (`==`), printing both values on mismatch. */
#define CHECK_EQ(expected, actual)                                                                 \
	do {                                                                                           \
		const auto &tfExpected_ = (expected);                                                      \
		const auto &tfActual_ = (actual);                                                          \
		++tfChecksRun;                                                                             \
		if(!(tfExpected_ == tfActual_)) {                                                          \
			TF_FAIL_("{} == {} failed: expected {}, got {}", #expected, #actual,                   \
					 tfFormatValue(tfExpected_), tfFormatValue(tfActual_));                        \
		}                                                                                          \
	} while(0)

/** Compares two expressions for inequality (`!=`), printing the value if equal. */
#define CHECK_NE(unexpected, actual)                                                               \
	do {                                                                                           \
		const auto &tfUnexpected_ = (unexpected);                                                  \
		const auto &tfActual_ = (actual);                                                          \
		++tfChecksRun;                                                                             \
		if(tfUnexpected_ == tfActual_) {                                                           \
			TF_FAIL_("{} != {} failed: both were {}", #unexpected, #actual,                        \
					 tfFormatValue(tfActual_));                                                    \
		}                                                                                          \
	} while(0)

/** Fails if @p expr does NOT throw an exception derived from `std::exception`. */
#define CHECK_THROWS(expr)                                                                         \
	do {                                                                                           \
		++tfChecksRun;                                                                             \
		bool tfThrew_ = false;                                                                     \
		try {                                                                                      \
			(void)(expr);                                                                          \
		} catch(const std::exception &) {                                                          \
			tfThrew_ = true;                                                                       \
		}                                                                                          \
		if(!tfThrew_) {                                                                            \
			TF_FAIL_("CHECK_THROWS({}) did not throw", #expr);                                     \
		}                                                                                          \
	} while(0)

/** Fails if @p expr throws an exception derived from `std::exception`. */
#define CHECK_NO_THROW(expr)                                                                       \
	do {                                                                                           \
		++tfChecksRun;                                                                             \
		try {                                                                                      \
			(void)(expr);                                                                          \
		} catch(const std::exception &tfErr_) {                                                    \
			TF_FAIL_("CHECK_NO_THROW({}) threw: {}", #expr, tfErr_.what());                        \
		}                                                                                          \
	} while(0)

/** Runs a `void fn()` test function and reports PASS/FAIL. */
#define RUN_TEST(fn)                                                                               \
	do {                                                                                           \
		const int tfBefore_ = tfChecksFailed;                                                      \
		++tfTestsRun;                                                                              \
		fn();                                                                                      \
		if(tfChecksFailed == tfBefore_) {                                                          \
			std::cout << "  PASS  " #fn "\n";                                                      \
		} else {                                                                                   \
			++tfTestsFailed;                                                                       \
			std::cout << "  FAIL  " #fn "\n";                                                      \
		}                                                                                          \
	} while(0)

/** Prints a summary; use as `return TEST_REPORT();` at the end of `main()`. */
inline int TEST_REPORT() {
	std::cout << std::format("  {}/{} tests passed ({} checks, {} failed)\n",
							 tfTestsRun - tfTestsFailed, tfTestsRun, tfChecksRun, tfChecksFailed);
	std::cout.flush();
	return tfTestsFailed == 0 ? 0 : 1;
}
