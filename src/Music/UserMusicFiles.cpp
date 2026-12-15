#include "Music/UserMusicFiles.h"

#include "Music/UserMusic.h"

void UserMusicFiles::Contribute(FileIndex& into) const
{
	for (const UserMusic::Entry& entry : UserMusic::Snapshot())
	{
		if (entry.status != UserMusic::Status_Ready)
			continue;

		into.Add(FileIndex::Key("Bgm\\" + entry.slotName + ".ogg"), entry.playPath);
	}
}
