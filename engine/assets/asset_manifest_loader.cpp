#include "engine/assets/asset_manifest_loader.h"
#include "engine/assets/json.h"
#include "engine/assets/json_object_keys.h"
#include "engine/core/file_path.h"

#include <stdexcept>
#include <string>

namespace labrador
{
	namespace
	{
		bool is_valid_entry_name(const std::string& name)
		{
			if (name.empty() || name == "." || name == "..")
			{
				return false;
			}
			for (const char ch : name)
			{
				const unsigned char byte = static_cast<unsigned char>(ch);
				if (byte < 0x20u || byte == 0x7Fu ||
					ch == '/' || ch == '\\' || ch == ':')
				{
					return false;
				}
			}
			return true;
		}

		bool has_relative_parent_segment(const std::string& directory)
		{
			if (directory.empty())
			{
				return false;
			}
			const bool is_abs = directory[0] == '/' || directory[0] == '\\' ||
				(directory.size() >= 2u && directory[1] == ':' &&
					((directory[0] >= 'A' && directory[0] <= 'Z') ||
					 (directory[0] >= 'a' && directory[0] <= 'z'))) ||
				path_from_utf8(directory).is_absolute();
			if (is_abs)
			{
				return false;
			}
			size_t start = 0;
			while (start <= directory.size())
			{
				size_t end = directory.find_first_of("/\\", start);
				if (end == std::string::npos)
				{
					end = directory.size();
				}
				if (directory.substr(start, end - start) == "..")
				{
					return true;
				}
				if (end == directory.size())
				{
					break;
				}
				start = end + 1;
			}
			return false;
		}
	}

	AssetManifest read_asset_manifest(const char* json_path)
	{
		// Every read below is a checked one. The manifest is the one file a
		// person edits by hand to add an asset, so a typo comes back as a
		// sentence naming the file and the group it was in rather than as an
		// assert a Release build has disarmed (T6) - which is what JsonValue is
		// for.
		const JsonDocument document = read_json_file(json_path);
		const JsonValue root = document.root();
		detail::reject_unknown_keys(root, { "assets" });

		AssetManifest manifest;
		manifest.source_path = document.source_path();

		const JsonValue groups = root.array("assets");
		for (size_t group_index = 0; group_index < groups.size(); ++group_index)
		{
			const JsonValue group = groups.at(group_index);
			detail::reject_unknown_keys(group, { "kind", "directory", "names", "optional" });

			// The kind and directory are the group's; only the name varies down
			// the list, which is the whole reason the file groups and the loader
			// does not.
			AssetEntry entry;
			entry.kind = group.identifier("kind");
			if (entry.kind.empty())
			{
				throw std::runtime_error(group.where() +
					": 'kind' must be non-empty.");
			}
			entry.directory = group.identifier("directory");
			if (has_relative_parent_segment(entry.directory))
			{
				throw std::runtime_error(group.where() +
					": relative 'directory' must not contain '..' segments.");
			}

			// Absent means required, the safe default (asset_manifest_loader.h).
			entry.optional =
				group.has("optional") ? group.boolean("optional") : false;

			const JsonValue names = group.array("names");
			for (size_t name_index = 0; name_index < names.size(); ++name_index)
			{
				const JsonValue name_value = names.at(name_index);
				entry.name = name_value.as_identifier();
				if (!is_valid_entry_name(entry.name))
				{
					throw std::runtime_error(name_value.where() +
						": asset entry name must be a non-empty file stem without path separators, drive colons, control characters, or '.'/'..'.");
				}
				manifest.entries.push_back(entry);
			}
		}

		return manifest;
	}
}
