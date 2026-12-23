#include <doctest/doctest.h>
#include "tools/linesweeper_capture/capture_script.h"

#include "tests/scratch_file.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

// The capture tool's script reader. Its refusals are what a person editing a
// script reads, so each one has to say what is wrong with that line.
namespace
{
	// A script in a file of its own, removed when the case ends.
	class ScriptFile final
	{
	public:
		explicit ScriptFile(const std::string& text) :
			file_("capture-script.txt", text)
		{
		}

		const std::filesystem::path& path() const
		{
			return this->file_.native_path();
		}

	private:
		labrador_tests::ScratchFile file_;
	};
}

TEST_CASE("a capture takes a file name and optionally paused, and says so")
{
	SUBCASE("one or two arguments are read")
	{
		const ScriptFile script("capture first.png\ncapture second.png paused\n");
		const std::vector<capture::Command> commands =
			capture::read_script(script.path());

		REQUIRE(commands.size() == 2);
		CHECK(commands[0].kind == capture::CommandKind::capture);
		CHECK(commands[0].file == "first.png");
		CHECK_FALSE(commands[0].paused);
		CHECK(commands[1].file == "second.png");
		CHECK(commands[1].paused);
	}

	SUBCASE("three arguments are refused with what capture takes")
	{
		const ScriptFile script("capture first.png paused extra\n");
		CHECK_THROWS_WITH_AS(capture::read_script(script.path()),
			doctest::Contains(":1: 'capture' takes a file name and, optionally, "
				"paused; not 3 arguments"),
			std::runtime_error);
	}

	SUBCASE("no argument is refused the same way")
	{
		const ScriptFile script("capture\n");
		CHECK_THROWS_WITH_AS(capture::read_script(script.path()),
			doctest::Contains(":1: 'capture' takes a file name and, optionally, "
				"paused; not 0 arguments"),
			std::runtime_error);
	}
}
