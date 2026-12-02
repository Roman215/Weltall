#pragma once

#include <string>

namespace Weltall
{
	/**
	 * The computer's own folder dialog, choosing the folder the game reads disc images from where they lie, besides Games
	 * (a device with a file picker copies them in instead: IMenuDeviceFiles).
	 */
	class IMenuDiscFolder
	{
	public:
		virtual ~IMenuDiscFolder() = default;
		/** Whether this computer has a folder dialog the game can open. */
		virtual bool CanChoose() const = 0;
		/** Opens the dialog; false when it cannot, or while it is open. The folder chosen is kept as the dialog closes. */
		virtual bool Choose() = 0;
		/** Whether the dialog is open. */
		virtual bool IsChoosing() const = 0;
		/** The folder in use besides Games, in UTF-8; empty when there is none. */
		virtual std::string Folder() const = 0;
	};
}
