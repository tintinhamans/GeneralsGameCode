#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineInterfaceStyleFiles.h"

#include <string>

using namespace GenOnlineInterfaceStyleFiles;

namespace
{
	// The path a file of the pack mounts at in the Retail style, or "-" when the style leaves it out.
	std::string RetailPath(const char* packPath)
	{
		std::string path(packPath);
		return KeepForRetailStyle(path.data()) ? std::string(path.c_str()) : std::string("-");
	}
}

TEST(GenOnlineInterfaceStyleFiles, RetailLoadsTheRetailLookLayoutsAtTheWindowPaths)
{
	EXPECT_EQ(RetailPath("RetailStyle\\Window\\Menus\\MainMenu.wnd"), "Window\\Menus\\MainMenu.wnd");
	EXPECT_EQ(RetailPath("RetailStyle\\Window\\ControlBar.wnd"), "Window\\ControlBar.wnd");
	EXPECT_EQ(RetailPath("retailstyle/window/menus/GenOnlineRCMessageMenu.wnd"), "window/menus/GenOnlineRCMessageMenu.wnd");
}

TEST(GenOnlineInterfaceStyleFiles, RetailLeavesTheRefitInterfaceOut)
{
	EXPECT_EQ(RetailPath("Window\\Menus\\MainMenu.wnd"), "-");
	EXPECT_EQ(RetailPath("Window\\Menus\\GenOnlineRCMessageMenu.wnd"), "-");
	EXPECT_EQ(RetailPath("Fonts\\IBMPlexSans-Bold.ttf"), "-");
	EXPECT_EQ(RetailPath("Art\\Textures\\GenOnline_UIKit.tga"), "-");
	EXPECT_EQ(RetailPath("Art\\Textures\\GenOnline_UnitInfo.tga"), "-");
	EXPECT_EQ(RetailPath("Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_UIKit.INI"), "-");
	EXPECT_EQ(RetailPath("Data\\INI\\GOUIColors.ini"), "-");
}

TEST(GenOnlineInterfaceStyleFiles, RetailKeepsTheDataBothStylesUse)
{
	EXPECT_EQ(RetailPath("Art\\Textures\\GenOnline_UIKit2.tga"), "Art\\Textures\\GenOnline_UIKit2.tga");
	EXPECT_EQ(RetailPath("Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_Shields.INI"), "Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_Shields.INI");
	EXPECT_EQ(RetailPath("Data\\Cursors\\GOHand.ani"), "Data\\Cursors\\GOHand.ani");
	EXPECT_EQ(RetailPath("Data\\GenOnline\\HeaderTemplate.ini"), "Data\\GenOnline\\HeaderTemplate.ini");
}

TEST(GenOnlineInterfaceStyleFiles, EachStyleLoadsItsOwnIconAtlas)
{
	EXPECT_EQ(RetailPath("Art\\Textures\\GenOnline_Icons.tga"), "-");
	EXPECT_EQ(RetailPath("Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_Icons.INI"), "-");
	EXPECT_EQ(RetailPath("RetailStyle\\Art\\Textures\\GenOnline_Icons.tga"), "Art\\Textures\\GenOnline_Icons.tga");
	EXPECT_EQ(RetailPath("RetailStyle\\Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_Icons.INI"),
		"Data\\INI\\MappedImages\\TextureSize_512\\ZZ_GenOnline_Icons.INI");
	EXPECT_TRUE(KeepForRefitStyle("Art\\Textures\\GenOnline_Icons.tga"));
	EXPECT_FALSE(KeepForRefitStyle("RetailStyle\\Art\\Textures\\GenOnline_Icons.tga"));
}

TEST(GenOnlineInterfaceStyleFiles, RefitLeavesTheRetailLookLayoutsOut)
{
	EXPECT_FALSE(KeepForRefitStyle("RetailStyle\\Window\\Menus\\MainMenu.wnd"));
	EXPECT_FALSE(KeepForRefitStyle("retailstyle/window/controlbar.wnd"));
	EXPECT_TRUE(KeepForRefitStyle("Window\\Menus\\MainMenu.wnd"));
	EXPECT_TRUE(KeepForRefitStyle("Fonts\\IBMPlexSans-Bold.ttf"));
	EXPECT_TRUE(KeepForRefitStyle("Data\\GenOnline\\HeaderTemplate.ini"));
}

TEST(GenOnlineInterfaceStyleFiles, AFolderThatOnlyStartsLikeRetailStyleIsNoRetailLookLayout)
{
	EXPECT_TRUE(KeepForRefitStyle("RetailStyleNotes\\readme.txt"));
	EXPECT_EQ(RetailPath("RetailStyleNotes\\readme.txt"), "RetailStyleNotes\\readme.txt");
}
