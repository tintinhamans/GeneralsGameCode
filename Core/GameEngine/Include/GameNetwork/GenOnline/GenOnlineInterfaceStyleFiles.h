#pragma once

#include <cctype>
#include <cstring>
#include <string>

// The files of a genonline_ data pack that an interface style mounts. A pack holds the Refit layouts under Window and the
// same layouts in the retail look under RetailStyle\Window (GenOnline/tools/genonline_wnd_layouts.py --look retail).
namespace GenOnlineInterfaceStyleFiles
{
	// A path inside a pack in lower case with forward slashes, the form the lists below use.
	inline std::string NormalizedPath(const char* path)
	{
		std::string normalized;
		for (const char* c = path; *c != '\0'; ++c)
		{
			normalized.push_back(*c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(*c))));
		}
		return normalized;
	}

	inline constexpr char RETAIL_STYLE_FOLDER[] = "retailstyle/";
	inline constexpr size_t RETAIL_STYLE_FOLDER_LENGTH = sizeof(RETAIL_STYLE_FOLDER) - 1;

	inline bool IsRetailStylePath(const std::string& normalized)
	{
		return normalized.compare(0, RETAIL_STYLE_FOLDER_LENGTH, RETAIL_STYLE_FOLDER) == 0;
	}

	// The Refit interface files that the Retail style leaves out: the Refit layouts, the kit art, the fonts and the GO colours. The
	// retail look layouts name none of them. The GO header templates stay, the GO screens drawn by code set their text with them.
	inline bool IsRefitInterfaceFile(const std::string& normalized)
	{
		static const char* const prefixes[] = { "window/", "fonts/" };
		static const char* const files[] = {
			"art/textures/genonline_uikit.tga",
			"art/textures/genonline_loadlogo.tga",
			"art/textures/genonline_van.tga",
			"art/textures/genonline_loadroad.tga",
			"art/textures/genonline_loadbubble.tga",
			"art/textures/genonline_unitinfo.tga",
			"art/textures/genonline_icons.tga",
			"data/ini/mappedimages/texturesize_512/zz_genonline_uikit.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_loadlogo.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_van.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_loadroad.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_loadbubble.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_unitinfo.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_icons.ini",
			"data/ini/mappedimages/texturesize_512/zz_genonline_logo.ini",
			"data/ini/gouicolors.ini" };
		for (const char* prefix : prefixes)
		{
			if (normalized.compare(0, std::strlen(prefix), prefix) == 0)
			{
				return true;
			}
		}
		for (const char* file : files)
		{
			if (normalized == file)
			{
				return true;
			}
		}
		return false;
	}

	// The Refit style mounts everything but the retail look layouts.
	inline bool KeepForRefitStyle(const char* path)
	{
		return !IsRetailStylePath(NormalizedPath(path));
	}

	// The Retail style mounts the retail look files at the pack root, so RetailStyle\Window\X.wnd loads as Window\X.wnd, and
	// leaves the Refit interface files out. The path is shortened in place.
	inline bool KeepForRetailStyle(char* path)
	{
		const std::string normalized = NormalizedPath(path);
		if (IsRetailStylePath(normalized))
		{
			std::memmove(path, path + RETAIL_STYLE_FOLDER_LENGTH, std::strlen(path + RETAIL_STYLE_FOLDER_LENGTH) + 1);
			return true;
		}
		return !IsRefitInterfaceFile(normalized);
	}
}
