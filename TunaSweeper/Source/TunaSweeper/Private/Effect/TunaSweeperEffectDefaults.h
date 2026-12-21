#pragma once

#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace TunaSweeperEffects
{
	// Call from BeginPlay. Cooked stateless emitters require Niagara's template
	// registry, which can still be empty during class default object construction.
	// Both /Game/Effects and /Game/FX are always cooked in DefaultGame.ini.
	inline void SetDefaultSystem(UNiagaraComponent& Component, const TCHAR* Path)
	{
		if (!Component.GetAsset())
		{
			if (UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path))
			{
				Component.SetAsset(System, /*bResetExistingOverrideParameters=*/false);
			}
		}
	}
}
