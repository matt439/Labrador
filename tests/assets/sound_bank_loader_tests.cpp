#include <doctest/doctest.h>

#include "engine/assets/sound_bank_loader.h"
#include "tests/scratch_file.h"

#include <array>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using namespace labrador;
using labrador_tests::ScratchFile;

// What a bank definition is allowed to say, and what comes out of it.
//
// NO DEVICE, IN EVERY CONFIGURATION. The parser produces the definition
// described in sound_bank_loader.h without opening a wave bank or creating
// voices. These cases require neither an audio API nor an output endpoint.
// The audio sample's original PCM and XWB are checked in; parsing a definition
// is tested separately from reading that container or playing its content.
//
// WHERE THE OTHER HALF IS. build_sound_bank needs a device to create voices
// against, so it is pinned in tests/audio/null/null_tests.cpp, which compiles in the
// configuration that has the headless backend. The split is the seam's: this
// file is above it and that one is across it.


TEST_CASE("a definition names its waves and its effect instances")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot", "hit", "engine" ],
		"create_effect_instance_for_each_wave": false,
		"sound_effect_instances": [
			{ "name": "engine_loop", "wave": "engine" }
		]
	})");

	const SoundBankDefinition definition =
		read_sound_bank_definition(definition_file.path().c_str());

	const std::vector<std::string> waves = { "shot", "hit", "engine" };
	// The order of `waves` is the index space a backend answers wave_index out
	// of when it has no container of its own to consult, so it is a property
	// worth pinning rather than an artefact of how the vector was filled.
	CHECK(definition.waves == waves);

	REQUIRE(definition.effects.size() == 1);
	CHECK(definition.effects[0].name == "engine_loop");
	CHECK(definition.effects[0].wave == "engine");

	// The path later failures name, such as a wave the bank does not hold.
	CHECK(definition.source_path == definition_file.path());
}

TEST_CASE("an effect may name a wave the wave list did not, and it joins the list")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot" ],
		"create_effect_instance_for_each_wave": false,
		"sound_effect_instances": [
			{ "name": "engine_loop", "wave": "engine" }
		]
	})");

	const SoundBankDefinition definition =
		read_sound_bank_definition(definition_file.path().c_str());

	// THIS IS THE ONE THING THE PARSE HAD TO LEARN FOR THE SEAM TO WORK. A
	// definition has always been allowed to build an instance over a wave the
	// `waves` array did not list - DirectXTK looked the name up in the .xwb, so
	// the array was advisory. A backend with no container has nothing else to
	// look in, so a wave nothing declares is a wave nothing can find, and the
	// list this parse produces has to be the union rather than the array.
	const std::vector<std::string> waves = { "shot", "engine" };
	CHECK(definition.waves == waves);
}

TEST_CASE("a definition can ask for one instance per wave")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot", "hit" ],
		"create_effect_instance_for_each_wave": true,
		"sound_effect_instances": [
			{ "name": "engine_loop", "wave": "engine" }
		]
	})");

	const SoundBankDefinition definition =
		read_sound_bank_definition(definition_file.path().c_str());

	// The per-wave instances first and the explicit ones after, which is
	// creation order and therefore handle order.
	REQUIRE(definition.effects.size() == 3);
	CHECK(definition.effects[0].name == "shot");
	CHECK(definition.effects[1].name == "hit");
	CHECK(definition.effects[2].name == "engine_loop");
}

TEST_CASE("two effect instances of one name is a content bug, and it says so")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot", "hit" ],
		"create_effect_instance_for_each_wave": false,
		"sound_effect_instances": [
			{ "name": "bang", "wave": "shot" },
			{ "name": "bang", "wave": "hit" }
		]
	})");

	// Registry::add refills a name's slot rather than rejecting it, so without
	// this check the second definition would quietly win and the first would
	// have been written for nothing. The throw names the file and the name,
	// because a content bug is found by whoever wrote the content (T6).
	CHECK_THROWS_WITH_AS(std::ignore =
		read_sound_bank_definition(definition_file.path().c_str()),
		doctest::Contains(definition_file.path().c_str()),
		std::runtime_error);
	CHECK_THROWS_WITH_AS(std::ignore =
		read_sound_bank_definition(definition_file.path().c_str()),
		doctest::Contains("'bang'"), std::runtime_error);
}

TEST_CASE("a name claimed by a per-wave instance is claimed")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot" ],
		"create_effect_instance_for_each_wave": true,
		"sound_effect_instances": [
			{ "name": "shot", "wave": "shot" }
		]
	})");

	// The per-wave instances are named after their waves, so an explicit
	// instance may collide with one without repeating itself anywhere a reader
	// would notice. It is the same defect and it gets the same throw.
	CHECK_THROWS_AS(std::ignore =
		read_sound_bank_definition(definition_file.path().c_str()),
		std::runtime_error);
}

TEST_CASE("a repeated wave is one wave")
{
	const ScratchFile definition_file("bank.json", R"({
		"waves": [ "shot", "shot" ],
		"create_effect_instance_for_each_wave": true,
		"sound_effect_instances": []
	})");

	const SoundBankDefinition definition =
		read_sound_bank_definition(definition_file.path().c_str());

	// A registry absorbs a repeat by refilling the slot, which is invisible and
	// produces one instance. A list is not a registry, so the repeat is dropped
	// in the parse instead and the count is the same.
	const std::vector<std::string> waves = { "shot" };
	CHECK(definition.waves == waves);
	CHECK(definition.effects.size() == 1);
}

TEST_CASE("a definition that is not there names itself")
{
	CHECK_THROWS_WITH_AS(std::ignore = read_sound_bank_definition(
		"no_such_sound_bank.json"), doctest::Contains("no_such_sound_bank.json"),
		std::runtime_error);
}

TEST_CASE("sound bank unknown keys name the file the object and the key")
{
	struct Refusal
	{
		const char* contents;
		const char* context;
		const char* key;
	};
	const std::array<Refusal, 3> cases = { {
		{ R"({"waves":[],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[],"volume":1})",
			"the document", "volume" },
		{ R"({"waves":["drone"],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[{"name":"drone_loop","wave":"drone","loping":true}]})",
			"sound_effect_instances[0]", "loping" },
		{ R"({"waves":["a"],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[{"name":"x","wave":"a"},{"name":"y","wave":"a","volume":0.5}]})",
			"sound_effect_instances[1]", "volume" },
	} };
	for (const Refusal& test : cases)
	{
		CAPTURE(test.contents);
		const ScratchFile file("bank.json", test.contents);
		try
		{
			std::ignore = read_sound_bank_definition(file.path().c_str());
			FAIL("unknown sound bank member was accepted");
		}
		catch (const std::runtime_error& error)
		{
			// A misspelt field a person expects to work is the quiet
			// disagreement T6 forbids, so a bank definition is held to the
			// same fixed schema as the manifest and the sprite sheet.
			const std::string message(error.what());
			CHECK(message.find(file.path()) != std::string::npos);
			CHECK(message.find(test.context) != std::string::npos);
			CHECK(message.find("has unknown key '") != std::string::npos);
			CHECK(message.find(test.key) != std::string::npos);
		}
	}
}

TEST_CASE("sound bank definition rejects wrong types, missing members, embedded NUL, and repeated keys")
{
	const char* bad_inputs[] = {
		R"([])",
		R"({"waves":"not_array","create_effect_instance_for_each_wave":false,"sound_effect_instances":[]})",
		R"({"waves":[],"create_effect_instance_for_each_wave":"no","sound_effect_instances":[]})",
		R"({"waves":["a\u0000b"],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[]})",
		R"({"waves":["a"],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[{"name":"x\u0000y","wave":"a"}]})",
		R"({"waves":[],"waves":[],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[]})",
		R"({"waves":["a"],"create_effect_instance_for_each_wave":false,"sound_effect_instances":[{"name":"x","name":"y","wave":"a"}]})",
	};
	for (const char* json : bad_inputs)
	{
		CAPTURE(json);
		const ScratchFile file("bad_bank.json", json);
		CHECK_THROWS_AS(std::ignore = read_sound_bank_definition(file.path().c_str()),
			std::runtime_error);
	}
}
