//  MinkowskiKart - a fun racing game with go-kart
//  Copyright (C) 2014-2015 Joerg Henrichs
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "states_screens/online/register_screen.hpp"

#include "config/player_manager.hpp"
#include "config/user_config.hpp"
#include "audio/sfx_manager.hpp"
#include "guiengine/screen_keyboard.hpp"
#include "guiengine/widgets/button_widget.hpp"
#include "guiengine/widgets/check_box_widget.hpp"
#include "guiengine/widgets/label_widget.hpp"
#include "guiengine/widgets/ribbon_widget.hpp"
#include "guiengine/widgets/text_box_widget.hpp"
#include "online/hosted_service.hpp"
#include "online/link_helper.hpp"
#include "online/request_manager.hpp"
#include "online/xml_request.hpp"
#include "states_screens/dialogs/registration_dialog.hpp"
#include "states_screens/dialogs/message_dialog.hpp"
#include "states_screens/main_menu_screen.hpp"
#include "states_screens/state_manager.hpp"
#include "states_screens/options/user_screen.hpp"
#include "utils/log.hpp"
#include "utils/translation.hpp"

#ifdef __SWITCH__
extern "C" {
  #define u64 uint64_t
  #define u32 uint32_t
  #define s64 int64_t
  #define s32 int32_t
  #include <switch/services/acc.h>
  #undef u64
  #undef u32
  #undef s64
  #undef s32
}
#endif

using namespace GUIEngine;
using namespace Online;
using namespace irr;
using namespace core;

// -----------------------------------------------------------------------------

RegisterScreen::RegisterScreen() : Screen("online/register.stkgui")
{
    m_existing_player = NULL;
    m_account_mode    = ACCOUNT_OFFLINE;
    m_parent_screen   = NULL;
}   // RegisterScreen

// -----------------------------------------------------------------------------
/** Without a service this screen only asks for a name, so everything that is
 *  needed for an online account is removed. All other functions of this class
 *  have to handle missing widgets.
 */
void RegisterScreen::loadedFromFile()
{
    if (HOSTED_SERVICE_AVAILABLE)
    {
        getWidget("name_box")->deleteChild("logo");
    }
    else
    {
        getWidget("register_box")->deleteChild("mode_tabs");
        Widget* name_box = getWidget("name_box");
        name_box->deleteChild("row_username");
        name_box->deleteChild("row_password");
        name_box->deleteChild("row_password_confirm");
        name_box->deleteChild("password_reset");
    }
    calculateLayout();
}   // loadedFromFile

// -----------------------------------------------------------------------------
/** Returns if there is no player yet. This screen is then the first one that a
 *  new player sees.
 */
bool RegisterScreen::isFirstStart() const
{
    return PlayerManager::get()->getNumPlayers() == 0;
}   // isFirstStart

// -----------------------------------------------------------------------------
void RegisterScreen::init()
{
    Widget* createUser = getWidget("create_user");
    if (createUser)
    {
        if (m_existing_player)
            createUser->setText(_("Rename"));
        else if (isFirstStart())
            createUser->setText(_("Welcome to Minkowski Kart"));
        else if (!HOSTED_SERVICE_AVAILABLE)
            createUser->setText(_("New Player"));
        else
            createUser->setText(_("Create User"));
    }

    TextBoxWidget* usernameWidget = getWidget<TextBoxWidget>("username");
    if (usernameWidget)
        usernameWidget->setText(L"");

    m_info_widget = getWidget<LabelWidget>("info");
    if (m_info_widget)
    {
        m_info_widget->setDefaultColor();
        m_info_widget->setText(L"", false);
    }

    m_options_widget = getWidget<RibbonWidget>("options");

    m_password_widget = getWidget<TextBoxWidget>("password");

    RibbonWidget* ribbon = getWidget<RibbonWidget>("mode_tabs");
    if (ribbon)
    {
        if (HOSTED_SERVICE_AVAILABLE && UserConfigParams::m_internet_status !=
            Online::RequestManager::IPERM_NOT_ALLOWED)
        {
            m_account_mode = ACCOUNT_NEW_ONLINE;
            ribbon->select("tab_new_online", PLAYER_ID_GAME_MASTER);
        }
        else
        {
            m_account_mode = ACCOUNT_OFFLINE;
            ribbon->select("tab_offline", PLAYER_ID_GAME_MASTER);
        }

        // Hide the tabs in case of a rename
        ribbon->setVisible(m_existing_player == NULL);
    }
    Screen::init();

    // If there is no player (i.e. first start of MK), suggest a name. The name
    // of the user account of the system is not used: others see the name of the
    // player in network games and on pictures.
    stringw username = "";
    if(m_existing_player)
    {
        username = m_existing_player->getName();
    }
    else if (isFirstStart())
    {
        // I18N: Suggested name of the player at the first start
        username = _("Player");
#if defined(__SWITCH__)
        AccountUid uid;
        // It's possible the user is using an app that doesn't need a user selection
        // We try the last opened user as well
        if(R_SUCCEEDED(accountInitialize(AccountServiceType_Application)))
        {
            if(R_SUCCEEDED(accountGetPreselectedUser(&uid)) || R_SUCCEEDED(accountGetLastOpenedUser(&uid)))
            {
                AccountProfile profile;
                if(R_SUCCEEDED(accountGetProfile(&profile, uid)))
                {
                    AccountProfileBase profileBase;
                    if(R_SUCCEEDED(accountProfileGet(&profile, NULL, &profileBase)))
                        username = profileBase.nickname;
                    accountProfileClose(&profile);
                }
            }
            accountExit();
        }
#endif
    }

    TextBoxWidget* local_username = getWidget<TextBoxWidget>("local_username");
    if (local_username)
    {
        local_username->setText(username);
        local_username->setFocusForPlayer(PLAYER_ID_GAME_MASTER);
    }

    if (m_password_widget)
        m_password_widget->setPasswordBox(true, L'*');
    TextBoxWidget* passwordConfirm = getWidget<TextBoxWidget>("password_confirm");
    if (passwordConfirm)
        passwordConfirm->setPasswordBox(true, L'*');

    m_signup_request = nullptr;
    m_info_message_shown = false;

    onDialogClose();
    makeEntryFieldsVisible();

    // The behaviour of the screen is slightly different at startup, i.e.
    // when it is the first screen: cancel will exit the game, and in
    // this case no 'back' error should be shown.
    bool has_player_profile = (PlayerManager::get()->getNumPlayers() > 0);
    IconButtonWidget* backWidget = getWidget<IconButtonWidget>("back");
    if (backWidget)
        backWidget->setVisible(has_player_profile);
    IconButtonWidget* cancelWidget = getWidget<IconButtonWidget>("cancel");
    if (cancelWidget)
        cancelWidget->setLabel(has_player_profile
            ? _("Cancel")
            : _("Exit game"));
}   // init

// -----------------------------------------------------------------------------
void RegisterScreen::setRename(PlayerProfile *player)
{
    m_existing_player = player;
}   // setRename

// -----------------------------------------------------------------------------
/** Will be called first time MK is started, when the 'internet yes/no' dialog
 *  is closed. Adjust the state of the online checkbox depending on that
 *  answer.
 */
void RegisterScreen::onDialogClose()
{
    bool online = HOSTED_SERVICE_AVAILABLE && UserConfigParams::m_internet_status
                  != Online::RequestManager::IPERM_NOT_ALLOWED;
    m_account_mode = online ? ACCOUNT_NEW_ONLINE : ACCOUNT_OFFLINE;

    RibbonWidget* ribbon = getWidget<RibbonWidget>("mode_tabs");
    if (ribbon)
    {
        if (m_account_mode == ACCOUNT_NEW_ONLINE)
        {
            ribbon->select("tab_new_online", PLAYER_ID_GAME_MASTER);
        }
        else
        {
            ribbon->select("tab_offline", PLAYER_ID_GAME_MASTER);
            // Set the account mode and the info text
            eventCallback(ribbon, "mode_tabs", PLAYER_ID_GAME_MASTER);
        }
    }
    if (!HOSTED_SERVICE_AVAILABLE && m_info_widget)
    {
        m_info_widget->setDefaultColor();
        m_info_widget->setText(
            _("This name is shown in races and high scores."), false);
        m_info_widget->setVisible(true);
    }
    makeEntryFieldsVisible();
}   // onDialogClose

// -----------------------------------------------------------------------------
void RegisterScreen::onFocusChanged(GUIEngine::Widget* previous,
                                    GUIEngine::Widget* focus,  int playerID)
{
    TextBoxWidget *online_name = getWidget<TextBoxWidget>("username");
    if (online_name && focus == online_name)
    {
        TextBoxWidget *local_name = getWidget<TextBoxWidget>("local_username");
        if (local_name && online_name->getText() == "")
            online_name->setText(local_name->getText());
    }
}   // onFocusChanged

// -----------------------------------------------------------------------------
/** Shows or hides the entry fields for online registration, depending on
 *  online mode.
 *  \param online True if an online account should be created.
 */
void RegisterScreen::makeEntryFieldsVisible()
{
    // In case of a rename, hide all other fields.
    if(m_existing_player)
    {
        if (m_info_widget) m_info_widget->setVisible(false);
        m_account_mode = ACCOUNT_OFFLINE;
    }

    bool online = m_account_mode != ACCOUNT_OFFLINE;
    if (getWidget("username")) getWidget("username")->setVisible(online);
    if (getWidget("label_username")) getWidget("label_username")->setVisible(online);
    if (m_password_widget) m_password_widget->setVisible(online);
    if (getWidget("label_password")) getWidget("label_password")->setVisible(online);

    bool new_account = online && (m_account_mode == ACCOUNT_NEW_ONLINE);
    if (getWidget("password_confirm")) getWidget("password_confirm")->setVisible(new_account);
    if (getWidget("label_password_confirm")) getWidget("label_password_confirm")->setVisible(new_account);

    if (getWidget("password_reset"))
        getWidget("password_reset")->setVisible(LinkHelper::isSupported() && (online && !new_account));
}   // makeEntryFieldsVisible

// -----------------------------------------------------------------------------
/** If necessary creates the local user.
 *  \param local_name Name of the local user.
 */
void RegisterScreen::handleLocalName(const stringw &local_name)
{
    if (local_name.size() == 0)
        return;

    // If a local player with that name does not exist, create one
    if(!PlayerManager::get()->getPlayer(local_name))
    {
        PlayerProfile *player;
        // If it's a rename, change the name of the player
        if(m_existing_player && local_name.size()>0)
        {
            m_existing_player->setName(local_name);
            player = m_existing_player;
        }
        else
        {
            player = PlayerManager::get()->addNewPlayer(local_name);
        }
        PlayerManager::get()->save();
        if (player)
        {
            PlayerManager::get()->setCurrentPlayer(player);
        }
        else
        {
            if (m_info_widget)
            {
                m_info_widget->setErrorColor();
                m_info_widget->setText(_("Could not create player '%s'.", local_name),
                                    false);
            }
        }
    }
    else
    {
        if (m_info_widget)
        {
            m_info_widget->setErrorColor();
            m_info_widget->setText(_("Could not create player '%s'.", local_name),
                                false);
        }
    }
}   // handleLocalName

// -----------------------------------------------------------------------------
/** Handles the actual registration process. It does some tests on id, password
 *  and email address, then submits a corresponding request.
 */
void RegisterScreen::doRegister()
{
    TextBoxWidget* local_username_widget = getWidget<TextBoxWidget>("local_username");
    stringw local_name = local_username_widget ? local_username_widget->getText().trim() : L"";
                       
    if (local_name.empty())
    {
        if (m_info_widget)
        {
            m_info_widget->setErrorColor();
            m_info_widget->setText(_("User name cannot be empty."), false);
        }
        return;
    }

    const bool first_start = isFirstStart();
    handleLocalName(local_name);

    // If no online account is requested, don't register
    if(m_account_mode==ACCOUNT_EXISTING_ONLINE)
    {
        core::stringw password = m_password_widget ? m_password_widget->getText() : L"";
        TextBoxWidget* username_widget = getWidget<TextBoxWidget>("username");
        core::stringw online_name = username_widget ? username_widget->getText().trim() : L"";
#ifndef SERVER_ONLY
        if (m_parent_screen)
            m_parent_screen->setNewAccountData(true, /*auto login*/true,
                                               online_name, password);
#endif
        StateManager::get()->popMenu();
        return;
    }
    else if(m_account_mode==ACCOUNT_OFFLINE)
    {
        m_existing_player = NULL;
        if (first_start && PlayerManager::getCurrentPlayer())
        {
            // The new player is already selected, so don't show the list of
            // players below this screen. Save that selection, too.
            PlayerManager::get()->save();
            StateManager::get()
                ->resetAndGoToScreen(MainMenuScreen::getInstance());
        }
        else
            StateManager::get()->popMenu();
        return;
    }

    TextBoxWidget* username_widget = getWidget<TextBoxWidget>("username");
    stringw username = username_widget ? username_widget->getText().trim() : L"";
    stringw password = m_password_widget ? m_password_widget->getText().trim() : L"";
    TextBoxWidget* password_confirm_widget = getWidget<TextBoxWidget>("password_confirm");
    stringw password_confirm = password_confirm_widget ? password_confirm_widget->getText().trim() : L"";

    if (m_info_widget) m_info_widget->setErrorColor();

    bool namecheck = false;
    for (unsigned i = 0; i < username.size(); i++)
    {
        if (!((username[i] >= '0' && username[i] <= '9') ||
            (username[i] >= 'a' && username[i] <= 'z') ||
            (username[i] >= 'A' && username[i] <= 'Z') ||
            username[i] == '.' || username[i] == '-' || username[i] == '_'))
        {
            namecheck = true;
            break;
        }
    }
    if (password != password_confirm)
    {
        if (m_info_widget) m_info_widget->setText(_("Passwords don't match!"), false);
    }
    else if (username == password)
    {
        if (m_info_widget) m_info_widget->setText(_("Online username and password must be different!"), false);
    }
    else if (namecheck)
    {
        if (m_info_widget) m_info_widget->setText(_("The online username can only contain alphanumeric characters, periods, dashes and underscores!"), false);
        // TODO: When setting a text, there should automatically be a check in the widget to see if the text-size has to be reduced
        // Currently, this string overflows with big text sizes, but any slight resizing of the window gets it to shrink back.
    }
    else if (username.size() < 3 || username.size() > 30)
    {
        if (m_info_widget) m_info_widget->setText(_("The online username must be between %i and %i characters long!", 3, 30), false);
    }
    else if (username[0]>='0' && username[0]<='9')
    {
        if (m_info_widget) m_info_widget->setText(_("The online username cannot start with a number!"), false);
    }
    else if (password.size() < 8 || password.size() > 30)
    {
        if (m_info_widget) m_info_widget->setText(_("The password must be between %i and %i characters long!", 8, 30), false);
    }
    else
    {
        if (m_info_widget) m_info_widget->setDefaultColor();
        // Skip RegistrationDialog and accept terms automatically
        acceptTerms();
        if (local_name.size() > 0)
        {
            PlayerProfile *player = PlayerManager::get()->getPlayer(local_name);
            if (player)
            {
#ifndef SERVER_ONLY
                if (m_parent_screen)
                    m_parent_screen->setNewAccountData(/*online*/true,
                                                       /*auto_login*/false,
                                                       username, password);
#endif
                player->setLastOnlineName(username);
                player->setWasOnlineLastTime(true);
            }
        }
        return;
    }

    SFXManager::get()->quickSound( "anvil" );
}   // doRegister

// -----------------------------------------------------------------------------
/** Called from the registration info dialog when 'accept' is clicked.
 */
void RegisterScreen::acceptTerms()
{
    if (m_options_widget) m_options_widget->setActive(false);

    TextBoxWidget* username_widget = getWidget<TextBoxWidget>("username");
    core::stringw username = username_widget ? username_widget->getText().trim() : L"";
    core::stringw password = m_password_widget ? m_password_widget->getText().trim() : L"";
    TextBoxWidget* password_confirm_widget = getWidget<TextBoxWidget>("password_confirm");
    core::stringw password_confirm = password_confirm_widget ? password_confirm_widget->getText().trim() : L"";

    m_signup_request = std::make_shared<XMLRequest>();
    m_signup_request->setApiURL(API::USER_PATH, "register");
    m_signup_request->addParameter("username",         username        );
    m_signup_request->addParameter("password",         password        );
    m_signup_request->addParameter("password_confirm", password_confirm);
    m_signup_request->addParameter("terms",            "on"            );
    m_signup_request->queue();
}   // acceptTerms

// -----------------------------------------------------------------------------

void RegisterScreen::onUpdate(float dt)
{
    if(m_signup_request)
    {
        if(m_options_widget && !m_options_widget->isActivated() && m_info_widget)
            m_info_widget->setText(StringUtils::loadingDots(_("Validating info")),
                                   false);

        if(m_signup_request->isDone())
        {
            if(m_signup_request->isSuccess())
            {
                new MessageDialog(
                    m_signup_request->getInfo(),
                    MessageDialog::MESSAGE_DIALOG_OK, NULL, false);
                // Set the flag that the message was shown, which will triger
                // a pop of this menu and so a return to the main menu
                m_info_message_shown = true;
            }
            else
            {
                // Error signing up, display error message
                if (m_info_widget)
                {
                    m_info_widget->setErrorColor();
                    m_info_widget->setText(m_signup_request->getInfo(), false);
                }
            }
            m_signup_request = nullptr;
            if (m_options_widget) m_options_widget->setActive(true);
        }
    }
    else if(m_info_message_shown && !ModalDialog::isADialogActive())
    {
        // Once the info message was shown (signup was successful), but the
        // message has been gone (user clicked on OK), go back to main menu
        StateManager::get()->popMenu();
    }
}   // onUpdate

// -----------------------------------------------------------------------------

void RegisterScreen::eventCallback(Widget* widget, const std::string& name,
                                const int playerID)
{
    if (name == "mode_tabs")
    {
        RibbonWidget *ribbon = static_cast<RibbonWidget*>(widget);
        std::string selection = ribbon->getSelectionIDString(PLAYER_ID_GAME_MASTER);
        if ( (selection == "tab_new_online" || selection == "tab_existing_online")
            && (UserConfigParams::m_internet_status == Online::RequestManager::IPERM_NOT_ALLOWED) )
        {
            if (m_info_widget)
            {
                m_info_widget->setErrorColor();
                m_info_widget->setText(_("Internet access is disabled, please enable it in the options"), false);
            }
            return;
        }
        else if (selection == "tab_offline")
        {
            if (m_info_widget)
            {
                m_info_widget->setDefaultColor();
                m_info_widget->setText(_("You can play without creating an online account.")
                    + L"\n\n"
                    + _("An online account is required for online multiplayer, "
                        "to be notified when friends are online, etc."), false);
                m_info_widget->setVisible(true);
            }
        }
        else
        {
            if (m_info_widget) m_info_widget->setVisible(false);
        }
        if (selection == "tab_new_online")
            m_account_mode = ACCOUNT_NEW_ONLINE;
        else if (selection == "tab_existing_online")
            m_account_mode = ACCOUNT_EXISTING_ONLINE;
        else if (selection == "tab_offline")
            m_account_mode = ACCOUNT_OFFLINE;

        makeEntryFieldsVisible();
    }
    else if (name=="options")
    {
        const std::string button = m_options_widget
                                 ? m_options_widget->getSelectionIDString(PLAYER_ID_GAME_MASTER)
                                 : "";
        if(button=="next")
        {
            doRegister();
        }
        else if(button=="cancel")
        {
            // We poop this menu, onEscapePress will handle the special case
            // of e.g. a fresh start of stk that is aborted.
            StateManager::get()->popMenu();
            onEscapePressed();
        }
    }
    else if (name == "password_reset")
    {
        // Open password reset page
        Online::LinkHelper::openURL(stk_config->m_password_reset_url);
    }
    else if (name == "back")
    {
        m_existing_player = NULL;
        StateManager::get()->escapePressed();
    }

}   // eventCallback

// -----------------------------------------------------------------------------
/** At the first start the enter key in the name field is the same as OK. This is
 *  not done later, because the key that opened this screen could still be held.
 */
EventPropagation RegisterScreen::filterActions(PlayerAction action,
                                               int deviceID,
                                               const unsigned int value,
                                               Input::InputType type,
                                               int playerId)
{
    if (action == PA_MENU_SELECT && value > Input::MAX_VALUE * 2 / 3 &&
        m_account_mode == ACCOUNT_OFFLINE && isFirstStart() &&
        !ModalDialog::isADialogActive() &&
        (!ScreenKeyboard::shouldUseScreenKeyboard() ||
        ScreenKeyboard::hasSystemScreenKeyboard()))
    {
        TextBoxWidget* name = getWidget<TextBoxWidget>("local_username");
        if (name && name->isFocusedForPlayer(PLAYER_ID_GAME_MASTER))
        {
            doRegister();
            return EVENT_BLOCK;
        }
    }
    return EVENT_LET;
}   // filterActions

// -----------------------------------------------------------------------------
bool RegisterScreen::onEscapePressed()
{
    m_existing_player = NULL;
    if (PlayerManager::get()->getNumPlayers() == 0)
    {
        // Must be first time start, and player cancelled player creation
        // so quit stk. At this stage there are two menus on the stack:
        // 1) The UserScreen,  2) RegisterStreen
        // Popping them both will trigger MK to close.
        StateManager::get()->popMenu();
        return true;
    }
    return true;
}   // onEscapePressed

