/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 09/12/2026 Esc in the shell presses the screen's Back button (GameClient/ShellEscape.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/ShellEscape.h"

#include "GameClient/EscapeRouting.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/Shell.h"
#include "GameClient/WindowLayout.h"

Bool ShellEscape::pressBackButton() const
{
	if (TheShell == nullptr || !TheShell->isShellActive() || TheWindowManager == nullptr || TheWindowManager->winIsModalActive())
		return FALSE;
	WindowLayout *screen = TheShell->top();
	if (screen == nullptr)
		return FALSE;

	// The top level windows, topmost first: a layout shown over the screen (the Options menu, which EA opens over the
	// main menu without the shell and whose own Esc handler never gets the key: its parent takes no focus) before
	// the screen; never anything under the screen.
	const EscapeRouting escapeRouting;
	for (GameWindow *root = TheWindowManager->winGetWindowList(); root != nullptr; root = root->winGetNext())
	{
		WindowLayout *layout = root->winGetLayout();
		if (root->winIsHidden() || layout == nullptr || layout->isHidden())
			continue;
		std::vector<GameWindow *> buttons;
		std::vector<ShellButton> shellButtons;
		this->collectButtons(root, buttons, shellButtons);
		const std::optional<std::size_t> buttonIndex = escapeRouting.shellBackButton(shellButtons);
		if (buttonIndex)
		{
			GameWindow *button = buttons.at(*buttonIndex);
			// What GadgetPushButtonInput sends for a click.
			TheWindowManager->winSendSystemMsg(button->winGetInstanceData()->getOwner(), GBM_SELECTED,
				(WindowMsgData)button, button->winGetWindowId());
			return TRUE;
		}
		if (layout == screen)
			return FALSE;
	}
	return FALSE;
}

void ShellEscape::collectButtons(GameWindow *window, std::vector<GameWindow *> &buttons, std::vector<ShellButton> &shellButtons) const
{
	if (BitIsSet(window->winGetStyle(), GWS_PUSH_BUTTON))
	{
		ShellButton shellButton;
		shellButton.name = window->winGetInstanceData()->m_decoratedNameString.str();
		shellButton.visible = this->isShown(window);
		shellButton.enabled = window->winGetEnabled();
		buttons.push_back(window);
		shellButtons.push_back(shellButton);
	}
	for (GameWindow *child = window->winGetChild(); child != nullptr; child = child->winGetNext())
		this->collectButtons(child, buttons, shellButtons);
}

Bool ShellEscape::isShown(GameWindow *window) const
{
	for (; window != nullptr; window = window->winGetParent())
	{
		if (window->winIsHidden())
			return FALSE;
	}
	return TRUE;
}
