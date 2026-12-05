#include "Subsystem/WheatEnemyContactSubsystem.h"

#include "AI/TunaSweeperEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "VillageCropField.h"

namespace
{
	constexpr int32 MaxContacts = 4;
	constexpr double CellSize = 240.0;
	constexpr double PlayerRange = 2400.0;
	constexpr int32 FirstEnemyFloat = 8;
	TAutoConsoleVariable<int32> EnableEnemyContact(TEXT("ts.Wheat.EnemyContact"), 1,
		TEXT("Enable bending village wheat around the four nearest enemies in the crop."));
	FIntPoint Cell(const FVector& P)
	{
		return {FMath::FloorToInt32(P.X / CellSize), FMath::FloorToInt32(P.Y / CellSize)};
	}
}

void UWheatEnemyContactSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_DedicatedServer) return;
	for (TActorIterator<AVillageCropField> It(&World); It; ++It)
	{
		auto* Wheat = It->Wheat.Get();
		if (!Wheat || !Wheat->GetStaticMesh()) continue;
		Fields.Add(*It);
		const FVector Extent = Wheat->GetStaticMesh()->GetBounds().BoxExtent;
		for (int32 I = 0; I < Wheat->GetInstanceCount(); ++I)
		{
			FTransform Pose;
			if (!Wheat->GetInstanceTransform(I, Pose, true)) continue;
			const FVector P = Pose.GetLocation();
			const FVector Size = Extent * Pose.GetScale3D().GetAbs();
			const double Radius = FMath::Max(Size.X, Size.Y) + 50.;
			const FIntPoint Min = Cell(P - FVector(Radius)), Max = Cell(P + FVector(Radius));
			for (int32 X = Min.X; X <= Max.X; ++X)
				for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
					Clumps.FindOrAdd({X, Y}).Add({*It, P, Radius});
		}
	}
}

bool UWheatEnemyContactSubsystem::IsTickable() const
{
	return Super::IsTickable() && !Fields.IsEmpty();
}

TStatId UWheatEnemyContactSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWheatEnemyContactSubsystem, STATGROUP_Tickables);
}

void UWheatEnemyContactSubsystem::SelectContacts(const FVector& PlayerPosition)
{
	TArray<ATunaSweeperEnemyCharacter*> Candidates;
	for (TActorIterator<ATunaSweeperEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::DistSquared(It->GetActorLocation(), PlayerPosition) <= FMath::Square(PlayerRange))
			Candidates.Add(*It);
	}
	Candidates.StableSort([&](const ATunaSweeperEnemyCharacter& A, const ATunaSweeperEnemyCharacter& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), PlayerPosition) < FVector::DistSquared(B.GetActorLocation(), PlayerPosition);
	});
	Contacts.Reset();
	for (auto* Enemy : Candidates)
	{
		const FVector Feet = Enemy->GetNavAgentLocation();
		const auto* Bucket = Clumps.Find(Cell(Feet));
		if (!Bucket) continue;
		FContact Contact;
		Contact.Enemy = Enemy;
		for (const FClump& Clump : *Bucket)
			if (FMath::Abs(Feet.Z - Clump.Position.Z) < 110. && FVector::DistSquared2D(Feet, Clump.Position) < FMath::Square(Clump.Radius))
				Contact.Fields.AddUnique(Clump.Field);
		if (Contact.Fields.IsEmpty()) continue;
		Contacts.Add(MoveTemp(Contact));
		if (Contacts.Num() == MaxContacts) break;
	}
}

void UWheatEnemyContactSubsystem::Tick(float DeltaTime)
{
	const bool bHadContacts = !Contacts.IsEmpty();
	RefreshIn -= DeltaTime;
	if (RefreshIn <= 0.f)
	{
		RefreshIn = .16f;
		const auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		const bool bNear = Player && Fields.ContainsByPredicate([&](const auto& Field)
		{
			return Field.IsValid() && Field->Wheat->Bounds.GetBox().ComputeSquaredDistanceToPoint(Player->GetActorLocation()) < FMath::Square(PlayerRange);
		});
		if (bNear && EnableEnemyContact.GetValueOnGameThread())
			SelectContacts(Player->GetActorLocation());
		else
			Contacts.Reset();
	}
	if (!bHadContacts && Contacts.IsEmpty()) return;
	for (const auto& Field : Fields)
	{
		if (!Field.IsValid()) continue;
		// Pack active slots first so untouched fields skip the entire shader loop.
		int32 Slot = 0;
		for (const FContact& Contact : Contacts)
		{
			auto* Enemy = Contact.Enemy.Get();
			if (Enemy && !Enemy->IsDead() && Contact.Fields.Contains(Field))
				Field->Wheat->SetCustomPrimitiveDataVector4(FirstEnemyFloat + 4 * Slot++, FVector4(Enemy->GetNavAgentLocation(), 1.));
		}
		// One zero sentinel terminates the loop; the component suppresses unchanged writes.
		if (Slot < MaxContacts)
			Field->Wheat->SetCustomPrimitiveDataVector4(FirstEnemyFloat + 4 * Slot, FVector4(0, 0, 0, 0));
	}
}
