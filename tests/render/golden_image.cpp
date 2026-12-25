#include "tests/render/golden_image.h"

#include "engine/core/file_path.h"

#include <doctest/doctest.h>
#include <lodepng.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <cstdio>
#endif
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
	// ---------------------------------------------------------------------
	// What the frame being checked is called
	// ---------------------------------------------------------------------

	// A doctest case name is an English sentence and a file name is not, so the
	// sentence becomes the file name by a rule with no exceptions in it:
	// lower-case, every run of anything that is not a letter or a digit becomes
	// one dash, and no dash at either end.
	//
	// The rule is lossy on purpose - two names differing only in punctuation
	// produce one slug - and that is safe for one reason: doctest already
	// refuses two cases with the same name, and a pair that differed only in a
	// comma would be a pair nobody could tell apart in a test log either.
	std::string slugify(const std::string& text)
	{
		std::string slug;
		slug.reserve(text.size());
		bool pending_dash = false;

		for (char character : text)
		{
			const bool is_digit = character >= '0' && character <= '9';
			const bool is_lower = character >= 'a' && character <= 'z';
			const bool is_upper = character >= 'A' && character <= 'Z';

			if (!is_digit && !is_lower && !is_upper)
			{
				pending_dash = true;
				continue;
			}

			if (pending_dash && !slug.empty())
			{
				slug.push_back('-');
			}
			pending_dash = false;
			slug.push_back(is_upper
				? static_cast<char>(character - 'A' + 'a')
				: character);
		}

		return slug;
	}

	// Which case is running, which subcases it is inside, and how many frames
	// each of those contexts has already read back.
	struct FrameNaming
	{
		std::string case_name;
		std::vector<std::string> subcases;
		std::vector<std::pair<std::string, int>> counts;
	};

	FrameNaming& naming()
	{
		static FrameNaming state;
		return state;
	}

	int& counter_for(const std::string& slug)
	{
		for (std::pair<std::string, int>& entry : naming().counts)
		{
			if (entry.first == slug)
			{
				return entry.second;
			}
		}
		naming().counts.emplace_back(slug, 0);
		return naming().counts.back().second;
	}

	// doctest tells a listener which case is running, and nothing else does.
	//
	// The alternative is a name handed to check_frame by every call site, which
	// is precisely the list this file exists so that nobody maintains: a case
	// added tomorrow is golden tomorrow, and a case that is renamed says so by
	// failing to find its image rather than by silently checking the old one.
	//
	// RESET ON REENTER AS WELL AS ON START, and that is not tidiness. A case
	// with two subcases runs its body twice, so a frame drawn OUTSIDE the
	// subcases is read back twice - it is the same frame both times and must
	// find the same name, not a second ordinal. THE ONE CASE SHAPED LIKE THAT
	// TODAY HAS ONE SUBCASE, NOT TWO: "read_back_buffer hands back exactly
	// back_buffer_size" reads its frame outside its single SUBCASE, so doctest
	// runs the body once and this reset has never yet been needed. It stays
	// because the shape it guards is one line away - a second subcase in that
	// case - and the failure would be an image quietly checked against the
	// wrong name.
	struct GoldenNames : doctest::IReporter
	{
		explicit GoldenNames(const doctest::ContextOptions&) {}

		void test_case_start(const doctest::TestCaseData& data) override
		{
			naming().case_name = data.m_name;
			naming().subcases.clear();
			naming().counts.clear();
		}

		void test_case_reenter(const doctest::TestCaseData& data) override
		{
			this->test_case_start(data);
		}

		void subcase_start(const doctest::SubcaseSignature& signature) override
		{
			naming().subcases.emplace_back(signature.m_name.c_str());
		}

		void subcase_end() override
		{
			if (!naming().subcases.empty())
			{
				naming().subcases.pop_back();
			}
		}

		void report_query(const doctest::QueryData&) override {}
		void test_run_start() override {}
		void test_run_end(const doctest::TestRunStats&) override {}
		void test_case_end(const doctest::CurrentTestCaseStats&) override {}
		void test_case_exception(const doctest::TestCaseException&) override {}
		void log_assert(const doctest::AssertData&) override {}
		void log_message(const doctest::MessageData&) override {}
		void test_case_skipped(const doctest::TestCaseData&) override {}
	};

	DOCTEST_REGISTER_LISTENER("labrador-golden-names", 0, GoldenNames);

	std::string frame_name()
	{
		std::string slug = slugify(naming().case_name);
		for (const std::string& subcase : naming().subcases)
		{
			slug += "--";
			slug += slugify(subcase);
		}

		// The ordinal appears from the second frame of a context onward, so the
		// common case - one case, one frame - keeps the sentence it came from
		// and nothing else. Counted per (case, subcase) rather than per case,
		// which is what stops a two-subcase body numbering its frames 1 and 2
		// on the first pass and 3 and 4 on the second.
		int& count = counter_for(slug);
		count++;
		if (count > 1)
		{
			slug += "--";
			slug += std::to_string(count);
		}
		return slug;
	}

	// ---------------------------------------------------------------------
	// PNG, through lodepng
	// ---------------------------------------------------------------------

	// A golden set is worth having only if a person can look at it, and a
	// change to one is reviewable only if the review tool can draw it. PNG is
	// what renders inline in a diff; the same 64x64 frame raw is sixteen
	// kilobytes nobody can read and nobody will check.
	//
	// BOUGHT, BECAUSE IT IS A FORMAT EDGE (T9), and one codec on every platform
	// rather than each platform's own. A browser has no codec this file can
	// call synchronously, and two codecs reading one set would be two claims
	// about what the set holds. The engine's PNG textures use the same port
	// (engine/render/png_file.h), but this file reads golden frames with no
	// premultiplying, so it calls lodepng itself.
	//
	// LOSSLESS BOTH WAYS, AND NOT ON TRUST. The encoder may store a frame in
	// whatever PNG colour type holds it exactly - RGB when every alpha is 255,
	// a palette when there are few enough colours - and read_png asks
	// lodepng::decode for 8-bit RGBA whatever it chose, with no colour
	// management anywhere on the path. The check-mode run that follows every
	// regeneration compares each frame against the file just written from it,
	// so a build where that stopped being true would fail once per image in
	// the set.
	bool read_file(const std::filesystem::path& path,
		std::vector<unsigned char>& bytes)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			return false;
		}
		bytes.assign(std::istreambuf_iterator<char>(file),
			std::istreambuf_iterator<char>());
		return !file.bad();
	}

	// On failure `error` names the path and the cause.
	bool write_png(const std::filesystem::path& path, int width, int height,
		const std::vector<unsigned char>& rgba, std::string& error)
	{
		std::vector<unsigned char> encoded;
		const unsigned failed = lodepng::encode(encoded, rgba,
			static_cast<unsigned>(width), static_cast<unsigned>(height));
		if (failed != 0)
		{
			error = "could not encode " + path.string() + ": " +
				lodepng_error_text(failed);
			return false;
		}

		std::error_code directory_error;
		std::filesystem::create_directories(path.parent_path(), directory_error);
		if (directory_error)
		{
			error = "could not create " + path.parent_path().string() + ": " +
				directory_error.message();
			return false;
		}

		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file.write(reinterpret_cast<const char*>(encoded.data()),
			static_cast<std::streamsize>(encoded.size()));
		if (!file)
		{
			error = "could not write " + path.string();
			return false;
		}
		return true;
	}

	bool read_png(const std::filesystem::path& path, int& width, int& height,
		std::vector<unsigned char>& rgba, std::string& error)
	{
		std::vector<unsigned char> encoded;
		if (!read_file(path, encoded))
		{
			error = "it is not there, or not readable";
			return false;
		}

		unsigned decoded_width = 0;
		unsigned decoded_height = 0;
		const unsigned failed = lodepng::decode(rgba, decoded_width,
			decoded_height, encoded, LCT_RGBA, 8);
		if (failed != 0)
		{
			error = std::string("it would not decode: ") +
				lodepng_error_text(failed);
			return false;
		}

		width = static_cast<int>(decoded_width);
		height = static_cast<int>(decoded_height);
		return true;
	}

	// ---------------------------------------------------------------------
	// Where the images live
	// ---------------------------------------------------------------------

	// LABRADOR_GOLDEN_DIR is the source folder, baked in by this folder's
	// CMakeLists, and it is deliberately NOT the copy-beside-the-executable
	// arrangement content/ uses. content/ is copied because loading it through
	// a relative path is part of what those cases exercise; a golden set is
	// exercised by nothing and is only ever read by this file and by a person.
	// A baked path means a regeneration writes where the images have to be
	// reviewed, and a deleted image is missing on the next run instead of
	// lingering in a build directory nobody cleaned.
	//
	// IN A BROWSER IT IS "/golden", the same folder embedded in the module at
	// link time, because a page has no file system but the one it carries. It
	// is still the source folder's contents, read rather than copied from a
	// build directory, and a change to an image relinks the page.
	std::filesystem::path golden_path(const std::string& slug)
	{
		return std::filesystem::path(LABRADOR_GOLDEN_DIR) / (slug + ".png");
	}

	// Beside the executable, because ctest runs from the build directory and a
	// failing run should leave its evidence where a CI job can collect it
	// without knowing anything about the source tree. In a browser that is the
	// page's memory, and tests/web/run_page.mjs copies the folder out
	// beside the page when the run ends, so a rejected frame lands in the same
	// place on both.
	std::filesystem::path actual_path(const std::string& slug)
	{
#if defined(__EMSCRIPTEN__)
		return std::filesystem::path("./golden-actual") /
			(slug + ".actual.png");
#else
		std::string dir = "./golden-actual";
		const char* env = nullptr;
#if defined(_WIN32)
		char* buffer = nullptr;
		size_t length = 0;
		if (_dupenv_s(&buffer, &length, "LABRADOR_GOLDEN_ACTUAL_DIR") == 0 &&
			buffer != nullptr)
		{
			if (*buffer != '\0')
			{
				dir = buffer;
			}
			std::free(buffer);
		}
#else
		env = std::getenv("LABRADOR_GOLDEN_ACTUAL_DIR");
		if (env != nullptr && *env != '\0')
		{
			dir = env;
		}
#endif
		std::ignore = env;
		return labrador::path_from_utf8(dir) / (slug + ".actual.png");
#endif
	}

	// Whether this run is a regeneration rather than a check.
	//
	// An environment variable rather than a command-line flag, and the reason
	// is tests/test_main.cpp: it is DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN and
	// every test suite shares it, so doctest owns argv and taking it back to
	// add one option would change the entry point of executables that have
	// no golden set. The variable reads the same from
	// ctest, from CMake and from a shell, which is all a regeneration needs.
	//
	// NEVER IN A BROWSER. A page cannot see the environment of the shell that
	// started it, and what it writes stays in its memory, so a regeneration
	// there would write a set nobody could review. The set is regenerated on
	// the desktop, and the browser is held to it.
	bool dumping()
	{
#if defined(_WIN32)
		return GetEnvironmentVariableW(L"LABRADOR_GOLDEN_DUMP", nullptr, 0) > 1;
#elif defined(__EMSCRIPTEN__)
		return false;
#else
		const char* value = std::getenv("LABRADOR_GOLDEN_DUMP");
		return value != nullptr && value[0] != '\0';
#endif
	}

	// ---------------------------------------------------------------------
	// How far a channel may move before it is a difference
	// ---------------------------------------------------------------------

	// ONE SET HAS TO SERVE SEVERAL RASTERISERS, and that is the whole of why
	// this number is not zero.
	//
	// RenderPixelTests runs against a hardware adapter on a machine with a
	// driver and against what a build machine offers, which is not the same
	// rasteriser and cannot be made to be one. There is no arrangement that
	// lets one checked-in set be exact for both: CI's Direct3D adapter,
	// SwiftShader and llvmpipe are three rasterisers of their own, so a set
	// generated on one would be inexact for every other run in exchange for
	// being exact there. Something has to give, and the honest place is here,
	// stated with the measurement that set it.
	//
	// WHAT CI'S RASTERISERS ARE. The Direct3D jobs explicitly request WARP
	// through LABRADOR_D3D_SOFTWARE_TEST and assert its actual name/software
	// classification. Separate default-OFF Release fixtures retain the normal
	// known-software refusal; they do not change this pixel allowance.
	// The wasm job's rasteriser is named,
	// because tests/web/run_page.mjs prints it: Chrome's SwiftShader,
	// behind ANGLE's Vulkan path.
	//
	// MEASURED, NOT GUESSED, with this number set to zero, against every image
	// the set held when the allowance was measured; images added since are
	// held to the same allowance and have not needed more. This machine's GPU
	// writes every frame byte for byte through all four desktop backends and
	// through Chrome's ANGLE. SwiftShader writes
	// every frame byte for byte too. WARP differs on two frames, both of them
	// blend cases, by 1. CI's run 41053232985 measured the runner's two:
	// its Direct3D adapter, under x64-debug and x64-release (and historically
	// x64-debug-d3d12 prior to v0.5.0), differs on five frames by 1 - the two blend cases and the three
	// frames drawn over a never-presented one, where a half is rounded the
	// other way - and its SwiftShader, in Chrome 156, on those three by 1,
	// though on the desktop it is exact. No frame anywhere moved by 2. So the
	// allowance is 1: exactly what the rasterisers measured here need.
	//
	// THE TEXT FRAMES ARE AMONG THE EXACT ONES BECAUSE THEIR ATLAS IS DECODED
	// BEFORE A DEVICE SEES IT. Decoded by each device, the font's BC2 atlas put
	// the same three rasterisers apart on every text frame - in green, by 5
	// where a glyph's fringe sampled an interpolated colour and by 9 where two
	// fringes overlap and the blend compounds it - because no specification
	// fixes how a decoder rounds a colour a third of the way between two
	// endpoints. That was the only term here that needed an allowance, it is
	// not one devices agree on, and pixel_test_harness.cpp takes it out by
	// drawing the atlas the engine's own decoder (block_decode.h) writes. The
	// device's BC2 decoder is still held to pixels, by a case whose blocks
	// decode exactly on every decoder.
	//
	// AND IT COSTS ALMOST NOTHING IT WAS BUYING. The drift this file exists to
	// catch is a term a backend keeps for itself going wrong there and not in
	// the others - its binding of the pixels-to-clip transform, a camera
	// prologue, a blend factor. Every one of those moves a glyph edge from 0 to 200-odd or blacks
	// a destination out entirely. Nothing in that class hides under 1.
	//
	// IF A RASTERISER EVER NEEDS MORE THAN THIS, the answer is to look at the
	// images and find the term that moved, not to raise the number. A
	// tolerance that grows to fit whatever failed is not a tolerance, and this
	// one is already the only inexact statement in the pixel contract.
	constexpr int allowed_channel_drift = 1;
}

bool golden::through_post_stage()
{
#if defined(_WIN32)
	return GetEnvironmentVariableW(L"LABRADOR_THROUGH_POST", nullptr, 0) > 1;
#elif defined(__EMSCRIPTEN__)
	// A page has no environment: run_page.mjs --query through_post.
	return emscripten_run_script_int(
		"new URLSearchParams(location.search).has('through_post') ? 1 : 0") != 0;
#else
	const char* value = std::getenv("LABRADOR_THROUGH_POST");
	return value != nullptr && value[0] != '\0';
#endif
}

void golden::check_frame(int width, int height,
	const std::vector<unsigned char>& rgba)
{
	const std::string slug = frame_name();
	const std::filesystem::path expected_file = golden_path(slug);

	// Every failure below leaves through the one CHECK_MESSAGE at the bottom,
	// carrying a report built here. doctest's message macros splice their
	// arguments into an expression of their own, so a string assembled with +
	// inside one of them will not compile - which is a good enough reason to
	// have a single place that reports and a single place that writes out the
	// frame somebody is going to want to look at.
	std::string report;

	if (dumping())
	{
		// AN IMAGE WHOSE PIXELS DID NOT MOVE IS LEFT AS IT IS, byte for byte,
		// so that what a regeneration changes in the tree is exactly the set
		// of frames that changed. Re-encoding every file would show a reviewer
		// every image modified whenever the encoder differed from the
		// one that wrote them, with no way to tell which ones to look at.
		int existing_width = 0;
		int existing_height = 0;
		std::vector<unsigned char> existing;
		std::string unread;
		if (read_png(expected_file, existing_width, existing_height, existing,
				unread) &&
			existing_width == width && existing_height == height &&
			existing == rgba)
		{
			return;
		}

		std::string error;
		if (!write_png(expected_file, width, height, rgba, error))
		{
			report = error;
		}
		CHECK_MESSAGE(report.empty(), report);
		return;
	}

	std::string error;
	int expected_width = 0;
	int expected_height = 0;
	std::vector<unsigned char> expected;
	const bool loaded = read_png(expected_file, expected_width,
		expected_height, expected, error);

	const size_t byte_count = static_cast<size_t>(width) *
		static_cast<size_t>(height) * 4;

	// A frame with no image to check against is a frame nobody has ever looked
	// at, which is the state this file exists to end (T6). Loud, and carrying
	// the one command that fixes it.
	if (!loaded)
	{
		report = "no golden image for this frame: " + expected_file.string() +
			" (" + error + "). Regenerate the set with LABRADOR_GOLDEN_DUMP=1"
			" and review every image the regeneration changes.";
	}
	else if (expected_width != width || expected_height != height ||
		rgba.size() != byte_count || expected.size() != byte_count)
	{
		// A backend that drew the right picture at the wrong size has not drawn
		// the right picture, and comparing the two byte for byte from here on
		// would read off the end of one of them.
		report = "golden " + slug + " is " + std::to_string(expected_width) +
			"x" + std::to_string(expected_height) + " (" +
			std::to_string(expected.size()) + " bytes), the frame is " +
			std::to_string(width) + "x" + std::to_string(height) + " (" +
			std::to_string(rgba.size()) + " bytes)";
	}
	else
	{
		size_t differing = 0;
		size_t beyond = 0;
		size_t first = byte_count;
		int worst = 0;

		for (size_t index = 0; index < byte_count; index += 4)
		{
			int delta = 0;
			for (size_t channel = 0; channel < 4; channel++)
			{
				const int difference =
					static_cast<int>(rgba[index + channel]) -
					static_cast<int>(expected[index + channel]);
				const int magnitude = difference < 0 ? -difference : difference;
				if (magnitude > delta)
				{
					delta = magnitude;
				}
			}

			if (delta == 0)
			{
				continue;
			}

			differing++;
			if (delta > worst)
			{
				worst = delta;
			}
			if (delta > allowed_channel_drift)
			{
				beyond++;
				if (first == byte_count)
				{
					first = index;
				}
			}
		}

		if (beyond != 0)
		{
			const size_t pixel = first / 4;
			const size_t x = pixel % static_cast<size_t>(width);
			const size_t y = pixel / static_cast<size_t>(width);

			// Every number a reader wants before opening the two images: how
			// much of the frame moved, how far any one channel moved, and where
			// to start looking. One pixel by one level is a filter or a fill
			// rule; half the frame by 255 is a transform.
			report = "golden mismatch: " + slug + "\n  " +
				std::to_string(beyond) + " of " +
				std::to_string(byte_count / 4) + " pixels differ by more than " +
				std::to_string(allowed_channel_drift) + " (" +
				std::to_string(differing) +
				" differ at all), worst channel by " + std::to_string(worst) +
				"\n  first at (" + std::to_string(x) + ", " +
				std::to_string(y) + "): golden rgba(" +
				std::to_string(expected[first]) + ", " +
				std::to_string(expected[first + 1]) + ", " +
				std::to_string(expected[first + 2]) + ", " +
				std::to_string(expected[first + 3]) + "), frame rgba(" +
				std::to_string(rgba[first]) + ", " +
				std::to_string(rgba[first + 1]) + ", " +
				std::to_string(rgba[first + 2]) + ", " +
				std::to_string(rgba[first + 3]) + ")\n  golden " +
				expected_file.string();
		}
#if defined(__EMSCRIPTEN__)
		else
		{
			// Report the already measured comparison on passes as well. Browser
			// logs can show drift even when it stays inside the allowance.
			std::printf("golden pass: %s, %zu pixels, %zu differing, allowance %d, worst channel %d\n",
				slug.c_str(), byte_count / 4, differing, allowed_channel_drift, worst);
		}
#endif
	}

	if (!report.empty())
	{
		std::string write_error;
		if (write_png(actual_path(slug), width, height, rgba, write_error))
		{
			report += "\n  frame  " + actual_path(slug).string();
		}
		else
		{
			report += "\n  frame  not written: " + write_error;
		}
	}

	CHECK_MESSAGE(report.empty(), report);
}

TEST_CASE("a golden frame that cannot be written says why")
{
	// A regeneration or a mismatch writes into a directory it may have to
	// create, and when that fails the cause is the one thing the developer
	// needs. A regular file where the directory should be makes either the
	// directory or the file fail, and both say which path it was.
	//
	// Named for this process, so two test runs at once never share it, and
	// anything a crashed run left under the name is removed first.
#if defined(_WIN32)
	const std::string process = std::to_string(GetCurrentProcessId());
#else
	const std::string process = std::to_string(static_cast<long>(getpid()));
#endif
	const std::filesystem::path blocker =
		std::filesystem::temp_directory_path() /
		("labrador_golden_write_blocker_" + process);
	struct BlockerGuard
	{
		const std::filesystem::path& path;
		~BlockerGuard()
		{
			std::error_code ignored;
			std::filesystem::remove_all(path, ignored);
		}
	} cleanup{ blocker };
	std::error_code removed;
	std::filesystem::remove_all(blocker, removed);
	{
		std::ofstream file(blocker, std::ios::binary | std::ios::trunc);
		REQUIRE(file.is_open());
	}

	std::string error;
	CHECK_FALSE(write_png(blocker / "frame.png", 1, 1,
		std::vector<unsigned char>(4, 255), error));
	CHECK(error.find(labrador::path_to_utf8(blocker)) != std::string::npos);
}
