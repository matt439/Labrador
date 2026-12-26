#include "bench/bench.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace bench
{
	namespace
	{
		std::vector<Result> all_results;

		// Enough repetitions that the median is not one sample's luck, and few
		// enough that the whole suite stays inside a ctest run somebody is
		// willing to wait for.
		constexpr int repetitions = 9;
		constexpr int warmup = 2;

		double median(std::vector<double>& samples)
		{
			std::sort(samples.begin(), samples.end());
			const size_t middle = samples.size() / 2;
			if (samples.size() % 2 == 1)
			{
				return samples[middle];
			}
			return (samples[middle - 1] + samples[middle]) / 2.0;
		}
	}

	Result run(const std::string& name, int64_t n,
		const std::function<void()>& body,
		const std::function<void()>& setup)
	{
		for (int i = 0; i < warmup; i++)
		{
			if (setup) { setup(); }
			body();
		}

		// Adaptively batch so each timed sample spans well above timer
		// quantization (>= 50 us), with or without per-call setup.
		constexpr double min_sample_ns = 50000.0;
		constexpr int max_batch = 1 << 16;
		int batch = 1;
		while (batch < max_batch)
		{
			double elapsed = 0.0;
			if (!setup)
			{
				const std::chrono::steady_clock::time_point probe_start =
					std::chrono::steady_clock::now();
				for (int j = 0; j < batch; ++j) { body(); }
				elapsed = std::chrono::duration<double, std::nano>(
					std::chrono::steady_clock::now() - probe_start).count();
			}
			else
			{
				for (int j = 0; j < batch; ++j)
				{
					setup();
					const std::chrono::steady_clock::time_point call_start =
						std::chrono::steady_clock::now();
					body();
					elapsed += std::chrono::duration<double, std::nano>(
						std::chrono::steady_clock::now() - call_start).count();
				}
			}
			if (elapsed >= min_sample_ns)
			{
				break;
			}
			batch *= 2;
		}

		std::vector<double> samples;
		samples.reserve(repetitions);

		for (int i = 0; i < repetitions; i++)
		{
			if (!setup)
			{
				const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
				for (int j = 0; j < batch; ++j) { body(); }
				const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();

				samples.push_back(std::chrono::duration<double, std::nano>(
					end - start).count() / static_cast<double>(batch));
			}
			else
			{
				double elapsed = 0.0;
				for (int j = 0; j < batch; ++j)
				{
					setup();
					const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
					body();
					const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
					elapsed += std::chrono::duration<double, std::nano>(end - start).count();
				}
				samples.push_back(elapsed / static_cast<double>(batch));
			}
		}

		Result result;
		result.name = name;
		result.n = n;
		result.median_ns = median(samples);
		return result;
	}

	const std::vector<Result>& results()
	{
		return all_results;
	}

	void record(const Result& result)
	{
		all_results.push_back(result);
	}

	void report()
	{
		std::printf("\n%-34s %10s %14s %12s\n",
			"case", "objects", "median (us)", "ns/object");
		std::printf("%-34s %10s %14s %12s\n",
			"----------------------------------", "----------",
			"--------------", "------------");

		std::string previous;
		for (const Result& r : all_results)
		{
			if (!previous.empty() && r.name != previous)
			{
				std::printf("\n");
			}
			previous = r.name;

			std::printf("%-34s %10lld %14.1f %12.1f\n",
				r.name.c_str(),
				static_cast<long long>(r.n),
				r.median_ns / 1000.0,
				r.ns_per_n());
		}
		std::printf("\n");
	}

	std::string check_scaling(const Result& small, const Result& large,
		double allowed_growth)
	{
		const double small_cost = small.ns_per_n();
		const double large_cost = large.ns_per_n();

		char message[512];

		if (small.n <= 0 || large.n <= small.n || allowed_growth <= 0.0)
		{
			std::snprintf(message, sizeof(message),
				"%s: invalid scaling comparison (small n=%lld, large n=%lld, "
				"allowed_growth=%.2f).",
				small.name.c_str(),
				static_cast<long long>(small.n),
				static_cast<long long>(large.n),
				allowed_growth);
			return message;
		}

		// A zero below has nothing to grow from: the clock did not resolve the
		// small case, or its body was optimised away. Either way no comparison
		// was made, and passing would claim one.
		if (small_cost <= 0.0 || large_cost <= 0.0)
		{
			std::snprintf(message, sizeof(message),
				"%s: non-positive per-object cost (small %.1f ns at n=%lld, "
				"large %.1f ns at n=%lld), so no scaling comparison was made.",
				small.name.c_str(),
				small.median_ns, static_cast<long long>(small.n),
				large.median_ns, static_cast<long long>(large.n));
			return message;
		}

		const double growth = large_cost / small_cost;
		if (growth <= allowed_growth)
		{
			return {};
		}

		std::snprintf(message, sizeof(message),
			"%s: per-object cost grew %.2fx between n=%lld (%.1f ns/object) "
			"and n=%lld (%.1f ns/object), allowed %.2fx. That is a change of "
			"complexity class, not a slow machine.",
			small.name.c_str(), growth,
			static_cast<long long>(small.n), small_cost,
			static_cast<long long>(large.n), large_cost,
			allowed_growth);
		return message;
	}
}
