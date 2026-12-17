#include "Retreat/RetreatSave.h"

#include "Game/TunaSweeperGameInstanceShared.h"
#include "Game/TunaSweeperSafeSave.h"
#include "Settings/TunaSweeperBuildFlavor.h"

namespace
{
	TunaSweeperSafeSave::FSaveValidator ValidateRetreat(int32 Slot)
	{
		return [Slot, Flavor = TunaSweeperBuildFlavor::GetName()](const USaveGame& Object)
		{
			const auto* Save = Cast<URetreatSave>(&Object);
			if (!Save || Slot <= 0 || Save->SlotIndex != Slot || Save->BuildFlavor != Flavor ||
				Save->ClearedIds.Contains(NAME_None)) return false;
			if (Save->Version == 1) return Save->Buildings.IsEmpty();
			if (Save->Version == 2)
			{
				for (const auto& Plan : Save->Buildings)
					if (!Plan.UpperFloors.IsEmpty() || !Plan.Stairs.IsEmpty()) return false;
			}
			else if (Save->Version != 3) return false;
			return RetreatLayout::IsValidSave(Save->Buildings);
		};
	}
}

FString URetreatSave::FilePath(int32 Slot)
{
	return TunaSweeperBuildFlavor::GetSaveGameDirectory() /
		FString::Printf(TEXT("%s%02d"), TunaSweeperSave::SaveSlotNamePrefix, Slot) / TEXT("WildwoodRetreat.sav");
}

bool URetreatSave::Exists(int32 Slot)
{
	const FString Path = FilePath(Slot);
	return FPaths::FileExists(Path) || FPaths::FileExists(TunaSweeperSafeSave::GetPreviousFilePath(Path));
}

bool URetreatSave::Delete(int32 Slot)
{
	return TunaSweeperSafeSave::DeleteSaveArtifacts(FilePath(Slot));
}

URetreatSave* URetreatSave::Load(int32 Slot)
{
	if (Exists(Slot))
	{
		const FString Path = FilePath(Slot);
		// Never replace a damaged or incompatible save with an empty plot.
		return Cast<URetreatSave>(TunaSweeperSafeSave::LoadSaveFileWithRecovery(
			Path, {TunaSweeperSafeSave::GetPreviousFilePath(Path)}, ValidateRetreat(Slot),
			nullptr, TunaSweeperSafeSave::EReadPolicy::RequireEnvelope));
	}

	auto* Save = NewObject<URetreatSave>();
	Save->SlotIndex = Slot;
	Save->BuildFlavor = TunaSweeperBuildFlavor::GetName();
	return Save;
}

bool URetreatSave::Write()
{
	Version = 3;
	return TunaSweeperSafeSave::SaveGameFileFailClosed(this, FilePath(SlotIndex), ValidateRetreat(SlotIndex),
		TunaSweeperSafeSave::EReadPolicy::RequireEnvelope);
}
