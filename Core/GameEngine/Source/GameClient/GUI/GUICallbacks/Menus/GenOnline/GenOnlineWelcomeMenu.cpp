/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////
// Author: Chris Huybregts, November 2001
// Description: Lan Lobby Menu
///////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineMenus.h"
#include "GameClient/GenOnlineMotd.h"
#include "GameClient/GenOnlineMotdImages.h"
#include "GameClient/GenOnlineUserSection.h"

#include "gamespy/peer/peer.h"

#include "Common/GameEngine.h"
#include "Common/GameSpyMiscPreferences.h"
#include "Common/CustomMatchPreferences.h"
#include "Common/GlobalData.h"
#include "Common/UserPreferences.h"
#include "Common/PlayerTemplate.h"

#include "GameClient/AnimateWindowManager.h"
#include "GameClient/Display.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameText.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/MessageBox.h"
#include "GameClient/GameWindowTransitions.h"

#include "GameNetwork/FirewallHelper.h"
#include "GameNetwork/GameSpyOverlay.h"

#include "GameNetwork/GameSpy/BuddyDefs.h"
#include "GameNetwork/GameSpy/BuddyThread.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PeerThread.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/GameSpy/MainMenuUtils.h"
#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
static Bool isShuttingDown = FALSE;
static Bool buttonPushed = FALSE;
static const char *nextScreen = nullptr;

// window ids ------------------------------------------------------------------------------
static NameKeyType parentWOLWelcomeID = NAMEKEY_INVALID;
static NameKeyType buttonBackID = NAMEKEY_INVALID;
static NameKeyType buttonQuickMatchID = NAMEKEY_INVALID;
static NameKeyType buttonLobbyID = NAMEKEY_INVALID;
static NameKeyType buttonBuddiesID = NAMEKEY_INVALID;
static NameKeyType buttonLadderID = NAMEKEY_INVALID;
static NameKeyType buttonMyInfoID = NAMEKEY_INVALID;

static NameKeyType listboxInfoID = NAMEKEY_INVALID;
static NameKeyType buttonOptionsID = NAMEKEY_INVALID;
// Window Pointers ------------------------------------------------------------------------
static GameWindow *parentWOLWelcome = nullptr;
static GameWindow *buttonBack = nullptr;
static GameWindow *buttonQuickMatch = nullptr;
static GameWindow *buttonLobby = nullptr;
static GameWindow *buttonBuddies = nullptr;
static GameWindow *buttonLadder = nullptr;
static GameWindow *buttonMyInfo = nullptr;
static GameWindow *buttonbuttonOptions = nullptr;
static WindowLayout *welcomeLayout = nullptr;
static Bool s_welcomeOpen = FALSE;
static GameWindow *listboxInfo = nullptr;

static GameWindow *staticTextServerName = nullptr;
static GameWindow *staticTextLastUpdated = nullptr;

static GameWindow *staticTextLadderWins = nullptr;
static GameWindow *staticTextLadderLosses = nullptr;
static GameWindow *staticTextLadderRank = nullptr;
static GameWindow *staticTextLadderPoints = nullptr;
static GameWindow *staticTextLadderDisconnects = nullptr;

static GameWindow *staticTextHighscoreWins = nullptr;
static GameWindow *staticTextHighscoreLosses = nullptr;
static GameWindow *staticTextHighscoreRank = nullptr;
static GameWindow *staticTextHighscorePoints = nullptr;

static UnicodeString gServerName;
void GenOnlineUpdateServerDisplay(UnicodeString serverName)
{
	if (staticTextServerName)
	{
		GadgetStaticTextSetText(staticTextServerName, serverName);
	}
	gServerName = serverName;
}


static void enableControls( Bool state )
{
	if (buttonQuickMatch)
		buttonQuickMatch->winEnable(state);
	if (buttonLobby)
		buttonLobby->winEnable(state);
}

//-------------------------------------------------------------------------------------------------
/** This is called when a shutdown is complete for this menu */
//-------------------------------------------------------------------------------------------------
static void shutdownComplete( WindowLayout *layout )
{

	isShuttingDown = FALSE;

	// hide the layout
	layout->hide( TRUE );

	// our shutdown is complete
	TheShell->shutdownComplete( layout, (nextScreen != nullptr) );

	if (nextScreen != nullptr)
	{
		TheShell->push(nextScreen);
	}

	nextScreen = nullptr;

}

//-------------------------------------------------------------------------------------------------
/** Handle Num Players Online data */
//-------------------------------------------------------------------------------------------------

static Int lastNumPlayersOnline = 0;
static Int s_shownMOTDRevision = -1;

static void updateNumPlayersOnline()
{
	s_shownMOTDRevision = GenOnlineServicesManager::GetInstance() == nullptr ? -1 : GenOnlineServicesManager::GetInstance()->GetMOTDRevision();
	GameWindow *playersOnlineWindow = TheWindowManager->winGetWindowFromId(
		nullptr, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextNumPlayersOnline") );

	if (playersOnlineWindow)
	{
		UnicodeString valStr;
		valStr.format(TheGameText->fetch("GUI:NumPlayersOnline"), lastNumPlayersOnline);
		GadgetStaticTextSetText(playersOnlineWindow, valStr);
	}

	if (listboxInfo)
	{
		GadgetListBoxReset(listboxInfo);
		AsciiString motd = GenOnlineServicesManager::GetInstance() == nullptr ? AsciiString() : AsciiString(GenOnlineServicesManager::GetInstance()->GetMOTD().c_str());
		std::vector<GenOnlineMotdRow> rows;
		GenOnlineMotdRows(motd, GameSpyColor[GSCOLOR_MOTD], rows);
		std::vector<std::string> imageIds;
		for (const GenOnlineMotdRow &row : rows)
		{
			GadgetListBoxAddEntryText(listboxInfo, row.text, row.color, -1, -1);
			if (!row.imageId.isEmpty())
				imageIds.push_back(row.imageId.str());
		}

		GenOnlineMotdImages::Prune(imageIds);
		const Int revision = s_shownMOTDRevision;
		for (size_t i = 0; i < rows.size(); ++i)
		{
			if (rows[i].imageId.isEmpty())
				continue;
			const Int rowIndex = (Int)i;
			GenOnlineMotdImages::Request(rows[i].imageId.str(), [revision, rowIndex](const Image *image, Int width, Int height)
				{
					// The row only belongs to the image while the same message shows in the open screen.
					if (!s_welcomeOpen || listboxInfo == nullptr || s_shownMOTDRevision != revision || rowIndex >= GadgetListBoxGetNumEntries(listboxInfo))
						return;
					Int fitWidth, fitHeight;
					GenOnlineMotdImages::FitWidth(width, height, GadgetListBoxGetColumnWidth(listboxInfo, 0) - 2, fitWidth, fitHeight);
					GadgetListBoxAddEntryImage(listboxInfo, image, rowIndex, 0, fitHeight, fitWidth);
				});
		}
	}
}

//-------------------------------------------------------------------------------------------------
/** Handle Overall Stats data */
//-------------------------------------------------------------------------------------------------
static std::map<AsciiString,float> s_winStats;
static float s_totalWinPercent = 0;




static void updateOverallStats()
{
	GenOnlineStatsInterface* pStatsInterface = GenOnlineServicesManager::GetInterface<GenOnlineStatsInterface>();
	if (pStatsInterface == nullptr)
	{
		return;
	}

	// The panel shows one total per side, so the check boxes of the generals stay hidden.
	for (const auto &entry : g_mapServiceIndexToPlayerTemplateString)
	{
		AsciiString wndName;
		wndName.format("WOLWelcomeMenu.wnd:Percent%s", entry.second.c_str());
		GameWindow *pWin = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY(wndName));
		if (pWin != nullptr && entry.second != "USA" && entry.second != "China" && entry.second != "GLA")
			pWin->winHide(TRUE);
	}

	pStatsInterface->GetGlobalStats([=](GlobalStats stats)
		{
			const char *sides[] = { "USA", "China", "GLA" };
			Int wins[3] = { 0, 0, 0 };
			Int matches[3] = { 0, 0, 0 };
			for (size_t i = 0; i < stats.matches.size() && i < stats.wins.size(); ++i)
			{
				const std::string &name = g_mapServiceIndexToPlayerTemplateString[(int)i];
				const Int side = name == "USA" || name.rfind("America", 0) == 0 ? 0
					: name.rfind("China", 0) == 0 ? 1
					: name.rfind("GLA", 0) == 0 ? 2 : -1;
				if (side < 0)
					continue;
				wins[side] += stats.wins[i];
				matches[side] += stats.matches[i];
			}
			for (Int side = 0; side < 3; ++side)
			{
				AsciiString wndName;
				wndName.format("WOLWelcomeMenu.wnd:Percent%s", sides[side]);
				GameWindow *pWin = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY(wndName));
				if (pWin == nullptr)
					continue;
				UnicodeString percStr;
				if (matches[side] > 0)
					percStr.format(L"%d%% (%d of %d)", (wins[side] * 100) / matches[side], wins[side], matches[side]);
				else
					percStr = L"No games yet";
				GadgetCheckBoxSetText(pWin, percStr);
			}
		});

	return;
	UnicodeString percStr;
	AsciiString wndName;
	GameWindow* pWin;

	if( s_totalWinPercent <= 0 )
		s_totalWinPercent = 1;  //prevent divide by zero

	std::map<AsciiString,float>::iterator it;
	for( it = s_winStats.begin();  it != s_winStats.end();  ++it )
	{
		int percent = REAL_TO_INT(100.0f * (it->second / s_totalWinPercent));
		percStr.format( TheGameText->fetch("GUI:WinPercent"), percent );
		wndName.format( "WOLWelcomeMenu.wnd:Percent%s", it->first.str() );
		pWin = TheWindowManager->winGetWindowFromId( nullptr, NAMEKEY(wndName) );
		GadgetCheckBoxSetText( pWin, percStr );
//x		DEBUG_LOG(("Initialized win percent: %s -> %s %f=%s", wndName.str(), it->first.str(), it->second, percStr.str() ));
	}
}


//-------------------------------------------------------------------------------------------------
/** Handle player stats */
//-------------------------------------------------------------------------------------------------

void GenOnlineUpdateLocalPlayerStats()
{
	GameWindow *welcomeParent = TheWindowManager->winGetWindowFromId( nullptr, NAMEKEY("WOLWelcomeMenu.wnd:WOLWelcomeMenuParent") );

	if (welcomeParent)
	{
		GenOnlinePopulatePlayerInfoWindows( "WOLWelcomeMenu.wnd" );
	}
	else
	{
		GenOnlinePopulatePlayerInfoWindows( "WOLQuickMatchMenu.wnd" );
	}
}

static Bool raiseMessageBoxes = FALSE;
//-------------------------------------------------------------------------------------------------
/** Initialize the WOL Welcome Menu */
//-------------------------------------------------------------------------------------------------
void GenOnlineWelcomeMenuInit( WindowLayout *layout, void *userData )
{
	updateNumPlayersOnline();

	nextScreen = nullptr;
	buttonPushed = FALSE;
	isShuttingDown = FALSE;
	s_welcomeOpen = TRUE;

	welcomeLayout = layout;

	//TheWOL->reset();

	parentWOLWelcomeID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:WOLWelcomeMenuParent" );
	buttonBackID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonBack" );
	parentWOLWelcome = TheWindowManager->winGetWindowFromId( nullptr, parentWOLWelcomeID );
	buttonBack = TheWindowManager->winGetWindowFromId( nullptr,  buttonBackID);
	buttonOptionsID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonOptions" );
	buttonbuttonOptions = TheWindowManager->winGetWindowFromId( nullptr,  buttonOptionsID);
	listboxInfoID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:InfoListbox" );

	listboxInfo = TheWindowManager->winGetWindowFromId( nullptr,  listboxInfoID);

	staticTextServerName = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextServerName" ));
	staticTextLastUpdated = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLastUpdated" ));

	staticTextLadderWins = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderWins" ));
	staticTextLadderLosses = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderLosses" ));
	staticTextLadderPoints = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderPoints" ));
	staticTextLadderRank = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextLadderRank" ));
	staticTextLadderDisconnects = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextDisconnects" ));

	staticTextHighscoreWins = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreWins" ));
	staticTextHighscoreLosses = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreLosses" ));
	staticTextHighscorePoints = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscorePoints" ));
	staticTextHighscoreRank = TheWindowManager->winGetWindowFromId( parentWOLWelcome,
		TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:StaticTextHighscoreRank" ));

	if (staticTextServerName)
	{
		GadgetStaticTextSetText(staticTextServerName, gServerName);
	}

	GameWindow *staticTextTitle = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextTitle"));

	if (staticTextTitle)
	{
		UnicodeString title;

		GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		if (pAuthInterface != nullptr)
		{
			title.format(L"Welcome back, %s", pAuthInterface->GetDisplayNameW().c_str());
			GadgetStaticTextSetText(staticTextTitle, title);
		}
	}

	if (GameWindow *staticTextCommunity = TheWindowManager->winGetWindowFromId(parentWOLWelcome, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextCommunity")))
	{
		GadgetStaticTextSetText(staticTextCommunity, UnicodeString(L"Today by side"));
	}

	// Clear some defaults


	//DEBUG_ASSERTCRASH(listboxInfo, ("No control found!"));

	buttonQuickMatchID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonQuickMatch" );
	buttonQuickMatch = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonQuickMatchID );

	buttonLobbyID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonCustomMatch" );
	buttonLobby = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonLobbyID );

	buttonBuddiesID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonBuddies" );
	buttonBuddies = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonBuddiesID );

	buttonMyInfoID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonMyInfo" );
	buttonMyInfo = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonMyInfoID );

	buttonLadderID = TheNameKeyGenerator->nameToKey( "WOLWelcomeMenu.wnd:ButtonLadder" );
	buttonLadder = TheWindowManager->winGetWindowFromId( parentWOLWelcome, buttonLadderID );

	// Show Menu
	layout->hide( FALSE );

	// Set Keyboard to Main Parent
	TheWindowManager->winSetFocus( parentWOLWelcome );


	enableControls( true );
	TheShell->showShellMap(TRUE);


	updateNumPlayersOnline();
	updateOverallStats();
	GenOnlineUpdateLocalPlayerStats();

	raiseMessageBoxes = TRUE;
	TheTransitionHandler->setGroup("WOLWelcomeMenuFade");

	GenOnlineUserSectionShow(parentWOLWelcome);

    // Update the communicator button anytime we get notifications
    GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
    if (pSocialInterface != nullptr)
    {
        // notifiactions callback
        pSocialInterface->RegisterForCallback_OnNumberGlobalNotificationsChanged([](int numNotifications)
            {
                GameWindow* button = TheWindowManager->winGetWindowFromId(nullptr, buttonBuddiesID);
                if (button != nullptr)
                {
                    UnicodeString buttonText;
                    if (numNotifications > 0)
                    {
                        buttonText.format(L"%s [%d]", TheGameText->fetch("GUI:Buddies").str(), numNotifications);
                    }
                    else
                    {
                        buttonText.format(L"%s", TheGameText->fetch("GUI:Buddies").str());
                    }
					button->winSetText(buttonText);
                }
            });

        // And also initialize it
        if (buttonBuddies != nullptr && pSocialInterface->GetNumTotalNotifications() > 0)
        {
            UnicodeString buttonText;
            buttonText.format(L"%s [%d]", TheGameText->fetch("GUI:Buddies").str(), pSocialInterface->GetNumTotalNotifications());
            buttonBuddies->winSetText(buttonText);
        }
    }
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu shutdown method */
//-------------------------------------------------------------------------------------------------
// A lobby invite opens the game list from the welcome screen as its Custom Match button does.
Bool GenOnlineWelcomeMenuOpenLobby()
{
	if (!s_welcomeOpen || isShuttingDown || buttonPushed)
	{
		return FALSE;
	}
	buttonPushed = TRUE;
	nextScreen = "Menus/GenOnlineCustomLobby.wnd";
	TheShell->pop();
	return TRUE;
}

void GenOnlineWelcomeMenuShutdown( WindowLayout *layout, void *userData )
{
	s_welcomeOpen = FALSE;
	GenOnlineUserSectionHide();
	listboxInfo = nullptr;
	buttonBuddies = nullptr;

	GenOnlineSocialInterface* pSocialInterface = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocialInterface != nullptr)
	{
		pSocialInterface->RegisterForCallback_OnNumberGlobalNotificationsChanged(nullptr);
	}

	delete TheFirewallHelper;
	TheFirewallHelper = nullptr;

	isShuttingDown = TRUE;

	// if we are shutting down for an immediate pop, skip the animations
	Bool popImmediate = *(Bool *)userData;
	if( popImmediate )
	{

		shutdownComplete( layout );
		return;

	}

	TheShell->reverseAnimatewindow();
	TheTransitionHandler->reverse("WOLWelcomeMenuFade");


	RaiseGSMessageBox();
}


//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu update method */
//-------------------------------------------------------------------------------------------------
void GenOnlineWelcomeMenuUpdate( WindowLayout * layout, void *userData)
{
	// We'll only be successful if we've requested to
	if(isShuttingDown && TheShell->isAnimFinished() && TheTransitionHandler->isFinished())
		shutdownComplete(layout);

	if (raiseMessageBoxes)
	{
		RaiseGSMessageBox();
		raiseMessageBoxes = FALSE;
	}

	// TODO_GENONLINE: We do this in multiple UIs, we should actually just do it in one place and send an event to every other screen
	if (GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->IsPendingFullTeardown())
	{
		GenOnlineServicesManager::GetInstance()->ConsumePendingFullTeardown();

		buttonPushed = TRUE;

		TheShell->pop();

		// Killing the websocket connection logs out, so no logout call is needed.
		TearDownGenOnline();
	}

	GenOnlineHandleBuddyResponses();

	// A MotdUpdate of the service replaces the message while the screen shows.
	if (s_welcomeOpen && GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->GetMOTDRevision() != s_shownMOTDRevision)
	{
		updateNumPlayersOnline();
	}
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType GenOnlineWelcomeMenuInput( GameWindow *window, UnsignedInt msg,
																			 WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
			UnsignedByte state = mData2;
			if (buttonPushed)
				break;

			switch( key )
			{

				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{

					//
					// send a simulated selected event to the parent window of the
					// back/exit button
					//
					if( BitIsSet( state, KEY_STATE_UP ) )
					{
						TheWindowManager->winSendSystemMsg( window, GBM_SELECTED,
																							(WindowMsgData)buttonBack, buttonBackID );

					}

					// don't let key fall through anywhere else
					return MSG_HANDLED;

				}

			}

		}

	}

	return MSG_IGNORED;
}

//-------------------------------------------------------------------------------------------------
/** WOL Welcome Menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType GenOnlineWelcomeMenuSystem( GameWindow *window, UnsignedInt msg,
														 WindowMsgData mData1, WindowMsgData mData2 )
{
	UnicodeString txtInput;

	switch( msg )
	{


		case GWM_CREATE:
			{

				break;
			}

		case GWM_DESTROY:
			{
				break;
			}

		case GWM_INPUT_FOCUS:
			{
				// if we're givin the opportunity to take the keyboard focus we must say we want it
				if( mData1 == TRUE )
					*(Bool *)mData2 = TRUE;

				return MSG_HANDLED;
			}

		case GBM_SELECTED:
			{
				if (buttonPushed)
					break;

				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

				if ( controlID == buttonBackID )
				{
					//DEBUG_ASSERTCRASH(TheGameSpyChat->getPeer(), ("No GameSpy Peer object!"));
					//TheGameSpyChat->disconnectFromChat();

					// Killing the websocket connection logs out, so no logout call is needed.
					// The teardown runs here once, because a pending one makes the update callback pop this screen again and restart its exit animation.
					GenOnlineServicesManager::GetInstance()->SetPendingFullTeardown(EGOTearDownReason::USER_REQUESTED_SILENT);
					GenOnlineServicesManager::GetInstance()->ConsumePendingFullTeardown();

					DEBUG_LOG(("Tearing down GenOnline from WOLWelcomeMenuSystem(GBM_SELECTED)\n"));

					buttonPushed = TRUE;

					TheShell->pop();
					TearDownGenOnline();

					/// @todo: log out instead of disconnecting
					//TheWOL->addCommand( WOL::WOLCOMMAND_LOGOUT );
					/**
					closeAllOverlays();
					TheShell->pop();
					delete TheWOL;
					TheWOL = nullptr;
					delete TheWOLGame;
					TheWOLGame = nullptr;
					**/

				}
				else if (controlID == buttonOptionsID)
				{
					GameSpyOpenOverlay( GSOVERLAY_OPTIONS );
				}
				else if (controlID == buttonQuickMatchID)
				{
					GameSpyMiscPreferences mPref;
					if ((TheDisplay->getWidth() != 800 || TheDisplay->getHeight() != 600) && mPref.getQuickMatchResLocked())
					{
						GSMessageBoxOk(TheGameText->fetch("GUI:GSErrorTitle"), TheGameText->fetch("GUI:QuickMatch800x600"));
					}
					else
					{
						buttonPushed = TRUE;
						nextScreen = "Menus/GenOnlineQuickMatchMenu.wnd";
						TheShell->pop();
					}
				}
				else if (controlID == buttonMyInfoID )
				{
					// TODO_GENONLINE: This needs work for unicode once we support this
					GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
					if (pAuthInterface != nullptr)
					{
						GenOnlineSetLookAtPlayer(pAuthInterface->GetUserID(), UnicodeString(pAuthInterface->GetDisplayNameW().c_str()));
						GameSpyToggleOverlay(GSOVERLAY_PLAYERINFO);
					}
				}
				else if (controlID == buttonLobbyID)
				{
					//TheGameSpyChat->clearGroupRoomList();
					//peerListGroupRooms(TheGameSpyChat->getPeer(), ListGroupRoomsCallback, nullptr, PEERTrue);

					buttonPushed = TRUE;
					nextScreen = "Menus/GenOnlineCustomLobby.wnd";
					TheShell->pop();


				}
				else if (controlID == buttonBuddiesID)
				{
					GameSpyToggleOverlay( GSOVERLAY_BUDDY );
				}
				else if (controlID == buttonLadderID)
				{
					TheShell->push("Menus/WOLLadderScreen.wnd");
				}
				break;
			}

		case GEM_EDIT_DONE:
			{
				break;
			}
		default:
			return MSG_IGNORED;

	}

	return MSG_HANDLED;
}
