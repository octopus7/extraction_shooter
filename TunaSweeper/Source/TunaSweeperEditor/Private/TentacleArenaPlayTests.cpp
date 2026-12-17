#if WITH_DEV_AUTOMATION_TESTS

#include "BossTest/TentacleArena.h"
#include "ArenaPassageTest.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Editor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Sound/SoundBase.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Environment/NearbyWaterReflection.h"
#include "Engine/GameViewportClient.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "TunaSweeperCollisionChannels.h"
#include "ArenaCapture.h"

namespace
{
	void CheckTentacleTurn(FAutomationTestBase& Test, ATentacleBoss& Boss, APawn& Player)
	{
		UProceduralMeshComponent* Arms[6] = {};
		for (auto* Part : TInlineComponentArray<UProceduralMeshComponent*>(&Boss))
		{
			for (int32 i=0; i<6; ++i)
				if (Part->GetName()==FString::Printf(TEXT("Arm%d"),i)) Arms[i] = Part;
		}
		FVector Previous[6];
		auto Tip = [&](int32 i) { return Arms[i]->GetProcMeshSection(0)->ProcVertexBuffer.Last().Position; };
		for (int32 i=0; i<6; ++i)
		{
			if (!Test.TestTrue(TEXT("All six limbs have a posed tip"), Arms[i] && Arms[i]->GetProcMeshSection(0)
				&& !Arms[i]->GetProcMeshSection(0)->ProcVertexBuffer.IsEmpty())) return;
			Previous[i] = Tip(i);
		}
		const FVector Start = Player.GetActorLocation();
		uint8 Raised = 0, Planted = 0;
		double Slip = 0;
		int32 LeastSupport = 6;
		// Cross the yaw seam in the first idle phase. Read the skinned mesh
		// rather than the planner, so idle movement cannot hide foot sliding.
		for (int32 Frame=1; Frame<=62; ++Frame)
		{
			Player.SetActorLocation(Start.RotateAngleAxis(FMath::Min(42.,Frame*1.1),FVector::UpVector));
			Boss.Tick(1.f/60.f);
			int32 Support = 0;
			for (int32 i=0; i<6; ++i)
			{
				const FVector Now = Tip(i);
				if (Now.Z > 60.) Raised |= 1<<i;
				if (Now.Z <= 4.)
				{
					++Support;
					if (Raised & (1<<i)) Planted |= 1<<i;
					if (Previous[i].Z <= 4.)
						Slip = FMath::Max(Slip,FVector::Dist2D(Previous[i],Now));
				}
				Previous[i] = Now;
			}
			LeastSupport = FMath::Min(LeastSupport,Support);
		}
		Test.TestTrue(TEXT("Support alternates while the head turns"),LeastSupport==3 && Planted==0x3f);
		Test.TestTrue(TEXT("Planted tips do not follow the shoulder or idle sway"), Slip < .1);
		Player.SetActorLocation(Start);
	}
}

enum class ETentacleStep : uint8
{
	Landing, Path, Roar, Rest, Windup, Strike, Unfold, TongueBurst, Opened, Retract, Recovered,
	Fan, Portrait, Surge, FirstVolley, Stagger, WeakVolley, Flank, Remains, Approach, Reward, Count
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FTentacleStep, FAutomationTestBase*, Test, ETentacleStep, Step);
bool FTentacleStep::Update()
{
	UWorld* World = GEditor->PlayWorld;
	auto* Mode = World ? World->GetAuthGameMode<ATentacleArenaMode>() : nullptr;
	if (!Test->TestTrue(TEXT("Arena started"), Mode && IsValid(Mode->Boss))) return true;
	auto* GI = Cast<UTunaSweeperGameInstance>(World->GetGameInstance());
	auto* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(World,0));
	if (!Test->TestTrue(TEXT("Isolated player"), GI && GI->IsCombatTestSession() && Player)) return true;
	auto CheckKit = [&]()
	{
		FTunaSweeperItemInstance Gun;
		FTunaSweeperItemDefinition Def;
		Test->TestTrue(TEXT("Loaded default rifle"), GI->TryGetEquipmentWeaponSlotItem(1,Gun,Def)
			&& Gun.ItemId == 1002 && Gun.LoadedAmmoCount == 30 && Gun.LoadedAmmoItemId == 2002);
		TArray<FTunaSweeperItemStack> Items;
		GI->GetPlayerInventoryItems(Items);
		int32 Rounds = 0;
		for (const auto& Item : Items)
		{
			if (Item.ItemId == INDEX_NONE) continue;
			Test->TestEqual(TEXT("Only rifle ammo"), Item.ItemId, 2002);
			Rounds += Item.Quantity;
		}
		Test->TestEqual(TEXT("Reserve"), Rounds, 170);
	};
	auto* Boss = Mode->Boss.Get();
	APlayerController* PC = World->GetFirstPlayerController();
	auto Part = [&Boss](FName Name) -> UProceduralMeshComponent*
	{
		for (auto* Mesh : TInlineComponentArray<UProceduralMeshComponent*>(Boss))
			if (Mesh->GetFName()==Name) return Mesh;
		return nullptr;
	};
	auto Sound = [&Boss](FName Name) -> UAudioComponent*
	{
		for (auto* Component : TInlineComponentArray<UAudioComponent*>(Boss))
			if (Component->GetFName()==Name) return Component;
		return nullptr;
	};
	auto VisibleVertices = [&](FName Name, FName Material)
	{
		auto* Mesh = Part(Name);
		if (!Mesh || !Mesh->IsVisible() || !Mesh->GetMaterial(0) ||
			Mesh->GetMaterial(0)->GetFName() != Material) return 0;
		auto* Section = Mesh->GetProcMeshSection(0);
		return Section && Section->bSectionVisible ? Section->ProcVertexBuffer.Num() : 0;
	};
	auto RifleKey = [PC](FKey Key, EInputEvent Event)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.f : 1.f, 1));
	};
	auto Shoot = [&](float Damage)
	{
		FHitResult Hit;
		const FVector Target = Boss->GetActorLocation() + FVector(0, 0, 110);
		const FVector Direction = (Target - Player->GetActorLocation()).GetSafeNormal2D();
		World->LineTraceSingleByChannel(Hit, Target - Direction * 800, Target, TunaSweeperCollisionChannels::Projectile,
			FCollisionQueryParams(NAME_None,false,Player));
		if (!Test->TestTrue(TEXT("Projectile trace hits boss"),Hit.GetActor() == Boss)) return 0.f;
		const auto Response = ITunaSweeperImpactResponseProvider::Execute_GetImpactResponse(Boss,Hit);
		const bool bTongue = Hit.GetComponent() && Hit.GetComponent()->GetFName()==TEXT("TongueHit");
		Test->TestTrue(TEXT("Only the exposed tongue substitutes its own liquid particles"),
			bTongue ? Response.bSuppressDecal && Response.EffectScaleMultiplier == 0.f
				: !Response.bSuppressDecal && Response.EffectScaleMultiplier == 1.f);
		return UGameplayStatics::ApplyPointDamage(Boss,Damage,Direction,Hit,Player->GetController(),Player,nullptr);
	};
	auto CheckTongue = [&](bool bExposed)
	{
		TInlineComponentArray<UProceduralMeshComponent*> Parts(Boss);
		UProceduralMeshComponent* Tongue = nullptr;
		bool bSeparateHeart = false;
		for (auto* Part : Parts)
		{
			if (Part->GetFName() == TEXT("Proboscis")) Tongue = Part;
			if (Part->GetFName() == TEXT("Heart")) bSeparateHeart = true;
		}
		Test->TestFalse(TEXT("No separate heart mesh"), bSeparateHeart);
		if (!Test->TestTrue(TEXT("Single continuous tongue surface"),
			Tongue && Tongue->IsVisible() && Tongue->GetNumSections() == 1)) return;
		const auto* Surface = Tongue->GetProcMeshSection(0);
		if (!Test->TestNotNull(TEXT("Posed tongue"), Surface)) return;
		const auto* Tissue = Tongue->GetMaterial(0);
		Test->TestTrue(TEXT("Tongue uses its vascular material"),
			Tissue && Tissue->GetFName() == TEXT("M_LingualTissue"));
		double Reach = 0.;
		int32 InnerVertices = 0;
		for (const auto& Vertex : Surface->ProcVertexBuffer)
		{
			Reach = FMath::Max(Reach, Vertex.Position.Size2D());
			if (Vertex.Color.A > 0) ++InnerVertices;
		}
		// The vertex alpha reveals the vessels only on the unfurled inner surface.
		Test->TestTrue(TEXT("Folded lips hide the inner tissue"),
			bExposed ? InnerVertices > Surface->ProcVertexBuffer.Num() / 10 : InnerVertices == 0);
		Test->TestTrue(TEXT("Tongue reach matches its pose"), bExposed ? Reach > 700. : Reach < 560.);
		const FVector Weak = Boss->GetWeakPointLocation();
		Test->TestTrue(TEXT("Exposed muscle rests on the floor"),
			!bExposed || (Weak.Size2D() > 480 && Weak.Size2D() < 560 && Weak.Z < 135));
		auto CrossesTongue = [&](double Along)
		{
			const FVector Forward = Weak.GetSafeNormal2D();
			const FVector Across = (FVector::UpVector ^ Forward)*325.;
			const FVector Center = Weak + Forward*Along;
			FHitResult Hit;
			World->LineTraceSingleByChannel(Hit, Center - Across, Center + Across,
				TunaSweeperCollisionChannels::Projectile, FCollisionQueryParams(NAME_None,false,Player));
			return Hit.GetActor() == Boss && Hit.GetComponent() && Hit.GetComponent()->GetFName() == TEXT("TongueHit");
		};
		Test->TestTrue(TEXT("Tongue only accepts shots while fully extended"), CrossesTongue(0.) == bExposed);
		if (bExposed)
		{
			const auto& Pulse = Tongue->GetCustomPrimitiveData().Data;
			Test->TestTrue(TEXT("Vessel animation phase reaches the material"),!Pulse.IsEmpty() && FMath::IsFinite(Pulse[0]));
			Test->TestTrue(TEXT("Both ends of the orange folds accept flank shots"), CrossesTongue(-108.) && CrossesTongue(108.));
			Test->TestFalse(TEXT("Pink trailing tip outside damage volume"), CrossesTongue(212.));
		}
	};
	auto Capture = [](const TCHAR* File)
	{
		ArenaCapture::Save(TEXT("Tentacle"),File);
	};
	const FVector Cover = FVector(-480,795,0).GetSafeNormal()*1160 + FVector(0,0,100);
	const FVector OpenWater(-870,0,100);
	// Count separate damage events without depending on the active difficulty multiplier.
	auto CountHits = [&](int32 Steps)
	{
		const auto* Vitals = Player->GetVitalsComponent();
		int32 Hits = 0;
		for (int32 i=0; i<Steps; ++i)
		{
			const float Before = Vitals->GetVitalsState().Health;
			Boss->Tick(.1f);
			if (Vitals->GetVitalsState().Health < Before) ++Hits;
		}
		return Hits;
	};
	auto CheckAmbush = [&](bool bEscape)
	{
		const auto* Vitals = Player->GetVitalsComponent();
		const auto Before = Vitals->GetVitalsState();
		Boss->Tick(1.3f);
		Boss->Tick(.86f);
		UStaticMeshComponent* Ring = nullptr;
		for (auto* Mark : TInlineComponentArray<UStaticMeshComponent*>(Boss))
			if (Mark->GetFName() == TEXT("Warning0")) Ring = Mark;
		auto* Arm = Part(TEXT("Arm0"));
		if (!Test->TestTrue(TEXT("Two consecutive uses of cover warn at the player's feet"),
			Ring && Ring->IsVisible() && FVector::Dist2D(Ring->GetComponentLocation(), Cover)<1 &&
			Arm && Arm->GetProcMeshSection(0))) return;
		const auto Tip = [Arm]() { return Arm->GetProcMeshSection(0)->ProcVertexBuffer.Last().Position; };
		Test->TestTrue(TEXT("Wrist travels underwater during the boil"), Tip().Z < -48);
		if (bEscape) Player->SetActorLocation(Cover-FVector(240,0,0));
		Boss->Tick(.46f);
		Test->TestTrue(TEXT("The boil stays fixed even if the player leaves"),
			Ring->IsVisible() && FVector::Dist2D(Ring->GetComponentLocation(), Cover)<1);
		Test->TestEqual(TEXT("No damage throughout the escape window"),Vitals->GetVitalsState().Health,Before.Health);
		Boss->Tick(.34f);
		Test->TestTrue(TEXT("The diving wrist breaks the surface behind the pillar"),
			!Ring->IsVisible() && Tip().Z > 300 && FVector::Dist2D(Tip(),Cover) < 165);
		const auto After = Vitals->GetVitalsState().Health;
		Test->TestTrue(bEscape ? TEXT("Leaving the warning avoids the ambush") : TEXT("Staying behind cover takes a hit"),
			bEscape ? Before.Health == After : Before.Health > After);
		Boss->Tick(1.4f);
		Test->TestEqual(TEXT("The retracting wrist does not hit twice"),Vitals->GetVitalsState().Health,After);
		Player->GetVitalsComponent()->SetVitalsState(Before);
	};
	auto CheckSeeds = [&](bool bCovered)
	{
		Boss->Tick(1.3f); // finish recovery or the pause after a slam
		Boss->Tick(.55f);
		auto* Seeds = Part(TEXT("Seeds"));
		Test->TestTrue(TEXT("No projectile during pod windup"), Seeds && !Seeds->IsVisible());
		Boss->Tick(.55f);
		Test->TestTrue(TEXT("Seeds leave the dorsal pods"),
			VisibleVertices(TEXT("Seeds"),TEXT("M_AbyssSkin")) > 0);
		const int32 Hits = CountHits(16);
		Test->TestEqual(bCovered ? TEXT("Pillar stops every seed") : TEXT("Three separate seed impacts"),
			Hits, bCovered ? 0 : 3);
		Test->TestTrue(TEXT("Volley clears its projectiles"), Seeds && !Seeds->IsVisible());
	};
	auto CheckMint = [&](bool bCovered)
	{
		Boss->Tick(1.3f);
		Boss->Tick(.7f);
		Test->TestTrue(TEXT("Mint attack warns before firing"),
			VisibleVertices(TEXT("MintWarning"),TEXT("M_MintWindup")) > 0);
		Test->TestEqual(TEXT("No damage during the warning"),CountHits(5),0);
		const int32 EarlyHits = CountHits(10);
		auto* Jet = Part(TEXT("MintJet"));
		if (Test->TestTrue(TEXT("Mint stream uses the translucent surface"),
			VisibleVertices(TEXT("MintJet"),TEXT("M_MintJet")) > 0 && Jet->GetMaterial(0)->GetBlendMode()==BLEND_Translucent))
		{
			const auto& Vertices = Jet->GetProcMeshSection(0)->ProcVertexBuffer;
			bool bValid = true;
			double MinFacing = 1, MaxFacing = -1;
			for (const auto& Vertex : Vertices)
			{
				bValid &= !Vertex.Position.ContainsNaN() && !Vertex.Normal.ContainsNaN() && Vertex.Normal.IsNormalized();
				const double Dot = Vertex.Normal.Z;
				MinFacing = FMath::Min(MinFacing,Dot);
				MaxFacing = FMath::Max(MaxFacing,Dot);
			}
			Test->TestTrue(TEXT("Liquid has finite, curved surface normals"), bValid && MinFacing < -.7 && MaxFacing > .7);
		}
		const auto* JetAudio = Sound(TEXT("JetAudio"));
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("Spray audio follows the jet"),JetAudio && JetAudio->IsPlaying());
		CheckTongue(false);
		int32 Hits = EarlyHits;
		if (bCovered && Jet)
		{
			// The trailing pool beside the pillar must outlast the first spray on the rock.
			// Look at the actual film centres, so silently moving one splash cannot pass.
			const auto* Vitals = Player->GetVitalsComponent();
			int32 Overlap = 0;
			const FVector Rock(-480,795,0);
			const FVector Across = FVector::UpVector ^ Rock.GetSafeNormal2D();
			bool bHighOnRock = false, bLowOnRock = false, bSpreadLeft = false, bSpreadRight = false;
			bool bTrailingJet = false, bTailLanded = false;
			for (int32 I = 0; I < 48; ++I)
			{
				const float Before = Vitals->GetVitalsState().Health;
				Boss->Tick(1.f/60.f);
				if (Vitals->GetVitalsState().Health < Before) ++Hits;
				bool bWater = false, bRock = false, bFarJet = false;
				if (const auto* Section = Jet->GetProcMeshSection(0); Section && Jet->IsVisible())
				{
					for (const FProcMeshVertex& V : Section->ProcVertexBuffer)
					{
						if (V.Color.A < 16) continue;
						// The flowing tube has negative V as its surface advects.
						// The landing sheets have V in [0,1] and a distinct film mask.
						if (V.Color.R == 64 && V.UV0.Y < -1.1 && V.Position.Size2D() > 1080.)
							bFarJet = true;
						const FVector Offset = V.Position-Rock;
						// The crown's ribbons fly sideways. The following streams
						// have scrolling phase in G and stay close to the stone.
						if (V.Color.R==64 && V.Color.G>0 && Offset.Size2D() < 136)
						{
							bHighOnRock |= Offset.Z > 112;
							bLowOnRock |= bHighOnRock && Offset.Z < 44 && I > 31;
						}
						if (V.Color.R==0 && Offset.Z > 134 && Offset.Size2D() < 310)
						{
							bSpreadLeft |= (Offset|Across) < -141;
							bSpreadRight |= (Offset|Across) > 141;
						}
						if (V.Color.R != 128 || V.UV0.Y > .01) continue;
						bWater |= V.Position.Size2D() > 1100.;
						bRock |= V.Position.Size2D() < 1000.;
					}
				}
				if (bWater && bRock)
				{
					++Overlap;
					bTrailingJet |= bFarJet;
					bTailLanded |= bTrailingJet && !bFarJet;
				}
			}
			Test->TestTrue(TEXT("The ricochet reaches both sides of cover"), bSpreadLeft && bSpreadRight);
			Test->TestTrue(TEXT("Runoff descends from the lip to the waterline"), bHighOnRock && bLowOnRock);
			Test->TestTrue(TEXT("An airborne tail clears the pillar, then lands"), bTailLanded);
			Test->TestTrue(TEXT("Water keeps landing beside the pillar while new spray hits rock"), Overlap >= 6);
			Hits += CountHits(12);
		}
		else Hits += CountHits(20);
		Test->TestEqual(bCovered ? TEXT("Pillar interrupts the jet") : TEXT("Sweep hits exactly once"),
			Hits, bCovered ? 0 : 1);
		auto* Cue = Part(TEXT("MintWarning"));
		Test->TestTrue(TEXT("Stream and cue clear after sweep"), Jet && Cue && !Jet->IsVisible() && !Cue->IsVisible());
		Test->TestTrue(TEXT("Spray audio stops after the sweep"),JetAudio && !JetAudio->IsPlaying());
	};
	if (Step == ETentacleStep::Landing)
	{
		CheckKit();
		Capture(TEXT("Entry.png"));
		Test->TestTrue(TEXT("Starts beside ladder"), Player->GetActorLocation().X < -3700);
		Test->TestFalse(TEXT("Entrance is safe"),Boss->IsAwake());
		Boss->SetActorTickEnabled(false);
		// Sweep a full player capsule along the walkable route.
		const auto* Capsule = Player->GetCapsuleComponent();
		FHitResult Obstacle;
		Test->TestFalse(TEXT("No blocker on approach"),World->SweepSingleByChannel(Obstacle,
			FVector(-3910,0,114),FVector(-820,0,114),FQuat::Identity,ECC_Pawn,
			FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),
			FCollisionQueryParams(NAME_None,false,Player)));
		Player->SetActorLocation(FVector(-2210,0,100));
		Boss->Tick(8.f);
		Test->TestFalse(TEXT("Corridor is safe"),Boss->IsAwake());
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, false);
	}
	else if (Step == ETentacleStep::Path)
	{
		Capture(TEXT("Passage.png"));
		Player->SetActorLocation(OpenWater);
		auto* Arm = Part(TEXT("Arm0"));
		auto* Body = Part(TEXT("Mantle"));
		auto* Spray = Part(TEXT("BreachSpray"));
		if (!Test->TestTrue(TEXT("Breach components"),Arm && Body && Spray && Arm->GetProcMeshSection(0)))
			return true;
		auto Tip = [Arm]() { return Arm->GetProcMeshSection(0)->ProcVertexBuffer.Last().Position; };
		auto* Call = Sound(TEXT("BreachAudio"));
		Test->TestTrue(TEXT("Water burst has a single non-looping audio cue"),
			Call && Call->GetSound() && !Call->GetSound()->IsLooping() && !Call->IsPlaying());
		Boss->Tick(.69f);
		Test->TestFalse(TEXT("Roots close before the first arm emerges"),Boss->IsAwake());
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, true);
		Boss->Tick(.88f);
		Test->TestTrue(TEXT("Nest wakes boss"),Boss->IsAwake());
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, true);
		Test->TestTrue(TEXT("Hook breaks water before the head"),
			Tip().Z>230 && Body->GetRelativeLocation().Z < -340);
		Boss->Tick(.43f);
		const FVector Foot = Tip();
		Test->TestTrue(TEXT("Hand plants with mantle still submerged"),
			FMath::Abs(Foot.Z)<10. && Body->GetRelativeLocation().Z < -340);
		Test->TestEqual(TEXT("Breach is protected"),Shoot(180),0.f);
		Boss->Tick(.67f);
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("Water audio begins on breakthrough"), Call && Call->IsPlaying());
		Test->TestTrue(TEXT("Hand supports the rising head"),
			Tip().Equals(Foot,1.) && Body->GetRelativeLocation().Z>313);
		Test->TestTrue(TEXT("Plume clears the mantle"),
			Spray->IsVisible() && Spray->GetProcMeshSection(0) &&
			Spray->GetProcMeshSection(0)->SectionLocalBox.Max.Z > 479.);
		Test->TestTrue(TEXT("Heavy spray covers the belly"), Spray->GetProcMeshSection(1) &&
			Spray->IsMeshSectionVisible(1) && Spray->GetProcMeshSection(1)->SectionLocalBox.Max.Z>365.);
		Boss->Tick(.37f);
		Test->TestTrue(TEXT("Landing carries the head below idle height"), Body->GetRelativeLocation().Z<185.);
		Boss->Tick(.56f);
		Test->TestTrue(TEXT("Spray clears before the roar"), !Spray->IsVisible() && Boss->GetEntranceTime()<0);
		ArenaTests::StartRoar(*Test, *Mode, 0.f);
	}
	else if (Step == ETentacleStep::Roar)
	{
		Capture(TEXT("Roar.png"));
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, true);
		ArenaTests::FinishRoar(*Test, *Mode);
		Test->TestEqual(TEXT("The roar itself deals no damage"), Player->GetVitalsComponent()->GetVitalsState().Health, 100.f);
	}
	else if (Step == ETentacleStep::Rest)
	{
		Capture(TEXT("Maw.png"));
		CheckTongue(false);
		if (FApp::CanEverRender())
		{
			auto* Reflection = Cast<ANearbyWaterReflection>(
				UGameplayStatics::GetActorOfClass(World, ANearbyWaterReflection::StaticClass()));
			auto* Mirror = Reflection ? Reflection->FindComponentByClass<USceneCaptureComponent2D>() : nullptr;
			if (Test->TestTrue(TEXT("Local water reflection is active"), Mirror && Mirror->TextureTarget))
			{
				Test->TestTrue(TEXT("Mirror is aligned to the top of the water"),
					FMath::Abs(Mirror->GetComponentLocation().Z + Mode->ArenaCamera->GetActorLocation().Z) < 2.);
				bool bReflectsBody = false, bReflectsTongue = false, bReflectsWarning = false;
				for (const auto& Component : Mirror->ShowOnlyComponents)
				{
					if (!Component.IsValid() || Component->GetOwner() != Boss) continue;
					bReflectsBody |= Component->GetFName() == TEXT("Mantle");
					bReflectsTongue |= Component->GetFName() == TEXT("Proboscis");
					bReflectsWarning |= Component->GetName().StartsWith(TEXT("Warning"));
				}
				Test->TestTrue(TEXT("The boss reflects without duplicating the warning"),
					bReflectsBody && bReflectsTongue && !bReflectsWarning);
			}
		}
		Boss->Tick(1.2f);
		Boss->Tick(.87f);
	}
	else if (Step == ETentacleStep::Windup)
	{
		Capture(TEXT("Warning.png"));
		const auto* Vitals = Player->GetVitalsComponent();
		const float Before = Vitals->GetVitalsState().Health;
		Boss->Tick(.7f);
		Test->TestTrue(TEXT("Standing in impact takes damage"), Vitals->GetVitalsState().Health < Before);
		Boss->Tick(.05f);
	}
	else if (Step == ETentacleStep::Strike)
	{
		Capture(TEXT("Slam.png"));
		Test->TestEqual(TEXT("Shell damage"),Shoot(180),180.f);
		Boss->Tick(.55f);
		Test->TestEqual(TEXT("Unfolding tongue protected"),Shoot(10),0.f);
	}
	else if (Step == ETentacleStep::Unfold)
	{
		Capture(TEXT("Unfold.png"));
		Boss->Tick(.51f);
		CheckTongue(true);
		Boss->Tick(.34f);
		Test->TestTrue(TEXT("Weak point exposed"),Boss->IsExposed());
		const int32 Flow = VisibleVertices(TEXT("TongueNectar"),TEXT("M_MireNectar"));
		Test->TestTrue(TEXT("Mouth secretes nectar before any tongue hit"),Flow > 0);
		Test->TestEqual(TEXT("Weak point multiplier"), Shoot(10),30.f);
		Boss->Tick(.10f);
		Test->TestTrue(TEXT("Tongue hit adds a burst to the continuing flow"),
			VisibleVertices(TEXT("TongueNectar"),TEXT("M_MireNectar")) > Flow);
	}
	else if (Step == ETentacleStep::TongueBurst)
	{
		Capture(TEXT("TongueBurst.png"));
		Boss->Tick(.56f);
	}
	else if (Step == ETentacleStep::Opened)
	{
		Capture(TEXT("Exposed.png"));
		if (FApp::CanEverRender())
			Test->TestTrue(TEXT("Tongue and player share a close firing view"),
				ArenaCapture::InFiringView(*PC,Player->GetActorLocation(),Boss->GetWeakPointLocation()));
		CheckTongue(true);
		Boss->Tick(3.94f);
		Test->TestTrue(TEXT("Five second opening remains active"), Boss->IsExposed());
		Boss->Tick(.07f);
		Test->TestFalse(TEXT("Retraction closes the weak point"), Boss->IsExposed());
		Test->TestEqual(TEXT("Swallowing tongue protected"), Shoot(10), 0.f);
		Boss->Tick(.42f);
	}
	else if (Step == ETentacleStep::Retract)
	{
		Capture(TEXT("Retract.png"));
		Boss->Tick(.47f);
	}
	else if (Step == ETentacleStep::Recovered)
	{
		Capture(TEXT("Recovered.png"));
		CheckTongue(false);
		auto* Nectar = Part(TEXT("TongueNectar"));
		Test->TestTrue(TEXT("Swallowing clears the nectar"), Nectar && !Nectar->IsVisible());
		Test->TestEqual(TEXT("Shell vulnerable again"),Shoot(10),10.f);
		Player->SetActorLocation(Cover);
		CheckSeeds(true);
		CheckMint(true);
		CheckAmbush(true);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(1.3f);
		Boss->Tick(.73f);
	}
	else if (Step == ETentacleStep::Fan)
	{
		Capture(TEXT("Fan.png"));
		const float BeforeDodge = Player->GetVitalsComponent()->GetVitalsState().Health;
		Player->SetActorLocation(FVector(0,800,100));
		Boss->Tick(1.f);
		Test->TestEqual(TEXT("Leaving the locked fan avoids damage"),
			Player->GetVitalsComponent()->GetVitalsState().Health, BeforeDodge);
		Player->SetActorLocation(FVector(-960,0,100));
		Boss->Tick(.8f);
		Boss->Tick(.12f);
		auto* Portrait = World->SpawnActor<ACameraActor>();
		const FVector Eye(-1150,420,1120);
		Portrait->SetActorLocationAndRotation(Eye, (FVector(-191,0,200)-Eye).Rotation());
		Portrait->GetCameraComponent()->SetFieldOfView(50);
		Portrait->GetCameraComponent()->SetConstraintAspectRatio(false);
		World->GetFirstPlayerController()->SetViewTarget(Portrait);
	}
	else if (Step == ETentacleStep::Portrait)
	{
		Capture(TEXT("Portrait.png"));
		World->GetFirstPlayerController()->SetViewTarget(Mode->ArenaCamera);
		TArray<AActor*> Pillars;
		UGameplayStatics::GetAllActorsWithTag(World,TEXT("MirePillar"),Pillars);
		Test->TestEqual(TEXT("Four cover pillars"),Pillars.Num(),4);
		Player->SetActorLocation(Cover);
		FHitResult Shield;
		World->LineTraceSingleByChannel(Shield,FVector(0,0,100),Player->GetActorLocation(),
			TunaSweeperCollisionChannels::Projectile,FCollisionQueryParams(NAME_None,false,Boss));
		Test->TestTrue(TEXT("Pillar blocks shots"),Pillars.Contains(Shield.GetActor()));
		CheckSeeds(true);
		Boss->Tick(1.3f);
		Boss->Tick(2.83f);
		const auto* SurgeAudio = Sound(TEXT("SurgeAudio"));
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("Wave sound accompanies the moving crest"), SurgeAudio && SurgeAudio->IsPlaying());
		TInlineComponentArray<UProceduralMeshComponent*> Parts(Boss);
		Test->TestTrue(TEXT("The shockwave reaches the pillars"), Parts.ContainsByPredicate(
			[](const UProceduralMeshComponent* Part) { return Part->GetFName() == TEXT("Crest") && Part->IsVisible(); }));
	}
	else if (Step == ETentacleStep::Surge)
	{
		Capture(TEXT("Cover.png"));
		auto* Vitals = Player->GetVitalsComponent();
		const auto BehindCover = Vitals->GetVitalsState();
		Boss->Tick(1.f);
		const auto* SurgeAudio = Sound(TEXT("SurgeAudio"));
		Test->TestTrue(TEXT("Wave sound stops when the crest clears"), SurgeAudio && !SurgeAudio->IsPlaying());
		Test->TestEqual(TEXT("Cover interrupts the shockwave"),Vitals->GetVitalsState().Health,BehindCover.Health);
		CheckAmbush(false);
		auto DodgeSlam = [&]()
		{
			const float Before = Vitals->GetVitalsState().Health;
			Player->SetActorLocation(Cover);
			Boss->Tick(1.3f);
			Player->SetActorLocation(OpenWater);
			Boss->Tick(1.5f);
			Boss->Tick(.85f);
			Test->TestEqual(TEXT("Dodged locked slam"),Vitals->GetVitalsState().Health,Before);
		};
		DodgeSlam();
		// Isolate the three open-water damage checks even on higher difficulties.
		CheckSeeds(false);
		Vitals->SetVitalsState(BehindCover);
		CheckMint(false);
		Vitals->SetVitalsState(BehindCover);
		DodgeSlam();
		Player->SetActorLocation(Cover);
		CheckSeeds(true);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(1.3f);
		const float BeforeWave = Vitals->GetVitalsState().Health;
		Boss->Tick(2.75f);
		Test->TestTrue(TEXT("Wave hits in open water"),Vitals->GetVitalsState().Health < BeforeWave);
		const float AfterHit = Vitals->GetVitalsState().Health;
		Boss->Tick(1.15f);
		Test->TestEqual(TEXT("Crest cannot multi-hit"),Vitals->GetVitalsState().Health,AfterHit);

		// Break the guard mid-flight and mid-sweep. The next attack should
		// start with clean visuals and no pending hits from the previous one.
		DodgeSlam();
		Boss->Tick(1.3f);
		Boss->Tick(1.06f);
		Test->TestTrue(TEXT("Seeds in flight before interrupt"),Part(TEXT("Seeds")) && Part(TEXT("Seeds"))->IsVisible());
		Test->TestEqual(TEXT("Crest can be staggered during volley"),Shoot(180),180.f);
		Test->TestFalse(TEXT("Volley cancelled on stagger"),Part(TEXT("Seeds")) && Part(TEXT("Seeds"))->IsVisible());
		Boss->Tick(1.1f);
		Boss->Tick(5.1f);
		Boss->Tick(.9f);
		Boss->Tick(.85f);
		Boss->Tick(1.78f);
		auto* Stream = Part(TEXT("MintJet"));
		Test->TestTrue(TEXT("Jet follows interrupted volley"),Stream && Stream->IsVisible());
		Test->TestEqual(TEXT("Stagger cancels active jet"),Shoot(180),180.f);
		auto* SpraySound = Sound(TEXT("JetAudio"));
		Test->TestTrue(TEXT("Jet and sound interrupted"),Stream && !Stream->IsVisible() && SpraySound && !SpraySound->IsPlaying());
		Boss->Tick(1.1f);
		CheckTongue(true);
		Test->TestEqual(TEXT("No residual damage after either break"),Vitals->GetVitalsState().Health,AfterHit);
		Test->TestEqual(TEXT("Break exposes a bonus target"),Shoot(10),30.f);
		Boss->Tick(.08f);
		const float RemainingHP = Boss->GetHealthFraction();
		Player->SetActorLocation(FVector(-1190,0,100));
		Player->SetActorLocation(FVector(-1900,0,100),true);
		Boss->Tick(.1f);
		Test->TestTrue(TEXT("Backtracking cannot reset the fight"),
			Player->GetActorLocation().X > -1410 && Boss->IsAwake() && Boss->GetHealthFraction() == RemainingHP);
		auto Restart = [&]()
		{
			Mode->ReturnToHub();
			Boss = Mode->Boss.Get();
			Boss->SetActorTickEnabled(false);
			Player = Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn());
			if (!Test->TestNotNull(TEXT("Reset replaces the player"),Player)) return false;
			ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, false);
			Player->SetActorLocation(OpenWater);
			return true;
		};
		if (!Restart()) return true;
		Test->TestTrue(TEXT("Reset clears dripping and detached droplets"),Part(TEXT("TongueNectar")) && !Part(TEXT("TongueNectar"))->IsVisible());
		Boss->Tick(2.52f);
		Test->TestTrue(TEXT("Re-entry restarts the breach"),Boss->GetEntranceTime() > 1.4f);
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, true);
		if (!Restart()) return true;
		const auto* Audio = Sound(TEXT("BreachAudio"));
		Test->TestTrue(TEXT("Interrupted breach clears the spray"),Part(TEXT("BreachSpray")) && !Part(TEXT("BreachSpray"))->IsVisible());
		Test->TestTrue(TEXT("Reset stops the sound and hides the encounter"),
			Audio && !Audio->IsPlaying() && Boss->IsHidden() && !Boss->IsAwake());
		Boss->Tick(3.6f);
		Boss->Tick(1.53f);
		CheckTentacleTurn(*Test, *Boss, *Player);
		// Leaving for another pillar breaks the chain even if the player is
		// covered by a different rock for the entirety of the next move.
		const FVector OtherCover(Cover.X,-Cover.Y,Cover.Z);
		Boss->Tick(.15f);
		Player->SetActorLocation(Cover);
		Boss->Tick(1.5f);
		Boss->Tick(.81f);
		CheckSeeds(true);
		Player->SetActorLocation(OtherCover);
		const float BeforeSwitch = Player->GetVitalsComponent()->GetVitalsState().Health;
		Boss->Tick(1.3f);
		Boss->Tick(4.15f);
		Boss->Tick(1.3f);
		Boss->Tick(.31f);
		auto Warnings = [&]()
		{
			int32 Count = 0;
			for (const auto* Mark : TInlineComponentArray<UStaticMeshComponent*>(Boss))
				if (Mark->GetName().StartsWith(TEXT("Warning")) && Mark->IsVisible()) ++Count;
			return Count;
		};
		Test->TestEqual(TEXT("Switching shelters preserves the normal triple strike"),Warnings(),3);
		Test->TestEqual(TEXT("Both pillars independently protect the player"),
			Player->GetVitalsComponent()->GetVitalsState().Health,BeforeSwitch);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(1.5f);
		Boss->Tick(.81f);

		// The player can also interrupt an ambush before it breaks the surface.
		Player->SetActorLocation(OtherCover);
		CheckSeeds(true);
		Boss->Tick(1.3f);
		Boss->Tick(3.85f);
		Boss->Tick(1.3f);
		Boss->Tick(.95f);
		Test->TestEqual(TEXT("A second shelter can trigger its own ambush"),Warnings(),1);
		const float BeforeInterrupt = Player->GetVitalsComponent()->GetVitalsState().Health;
		Test->TestEqual(TEXT("Can stagger during an ambush"),Shoot(180.f),180.f);
		Test->TestEqual(TEXT("Stagger clears the ambush marker"),Warnings(),0);
		Boss->Tick(.5f);
		Boss->Tick(.62f);
		Test->TestTrue(TEXT("Stagger cancels the submerged hit"),
			Boss->IsExposed() && Player->GetVitalsComponent()->GetVitalsState().Health == BeforeInterrupt);
		Shoot(2000);
		Test->TestEqual(TEXT("Defeated"),Boss->GetHealthFraction(),0.f);
		Boss->Tick(1.1f);
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, false);
		// The test normally drives ticks manually. Re-enable them so the
		// final pose must actually put the actor to sleep.
		Boss->SetActorTickEnabled(true);
		Boss->Tick(.51f);
		ArenaTests::CheckRemains(*Test, *Boss);
		Mode->ReturnToHub();
		Test->TestEqual(TEXT("Fresh attempt"),Mode->Boss->GetHealthFraction(),1.f);
		Test->TestFalse(TEXT("Safe on reset"),Mode->Boss->IsAwake());
		CheckKit();
	}
	else if (Step == ETentacleStep::FirstVolley)
	{
		Boss->SetActorTickEnabled(false);
		PC->SetIgnoreLookInput(true);
		Player->SetActorLocation(FVector(-870,0,100));
		Boss->Tick(3.6f);
		Boss->Tick(1.53f);
		Player->SetActorRotation(FRotator::ZeroRotator);
		Player->SetAimWorldPoint(FVector(0,0,124));
		RifleKey(EKeys::RightMouseButton,IE_Pressed);
		RifleKey(EKeys::LeftMouseButton,IE_Pressed);
	}
	else if (Step == ETentacleStep::Stagger)
	{
		RifleKey(EKeys::LeftMouseButton,IE_Released);
		Test->TestTrue(TEXT("Real rifle spent ammo"),GI->GetWeaponLoadedAmmoCount(1) < 30);
		Test->TestTrue(TEXT("Live bullets damage and stagger the shell"),
			Boss->GetHealthFraction() < 1.f && Boss->GetStaggerFraction() > 0.f);
		Shoot(180.f);
		Boss->Tick(1.07f);
		Test->TestTrue(TEXT("Live-fire target is exposed"),Boss->IsExposed());
		Player->SetAimWorldPoint(Boss->GetWeakPointLocation());
		RifleKey(EKeys::LeftMouseButton,IE_Pressed);
	}
	else if (Step == ETentacleStep::WeakVolley)
	{
		RifleKey(EKeys::LeftMouseButton,IE_Released);
		RifleKey(EKeys::RightMouseButton,IE_Released);
		const float Spent = 30-GI->GetWeaponLoadedAmmoCount(1);
		// The kit's rifle deals 12 damage per round. At least one shot must
		// receive the tongue multiplier, even allowing for any missed bullets.
		Test->TestTrue(TEXT("Rifle hits exposed organ at bonus damage"),
			(1.f-Boss->GetHealthFraction())*ATentacleBoss::MaxHP > 180.f+Spent*12.f+.5f);
		Capture(TEXT("TongueShot.png"));

		// After one recovery, break the guard from a different side. Advance in
		// small increments so the head actually turns through the new angle.
		Boss->Tick(5.1f);
		Boss->Tick(.9f);
		Player->SetActorLocation(FVector(0,870,100));
		Test->TestEqual(TEXT("Second guard break from flank"),Shoot(180.f),180.f);
		for (int32 Frame = 0; Frame < 33; ++Frame) Boss->Tick(1.f/30.f);
		Test->TestTrue(TEXT("Tongue follows the new attacker direction"), Boss->GetWeakPointLocation().Y > 480.);
		CheckTongue(true);
		Player->SetActorRotation(FRotator(0,-90,0));
		Player->SetAimWorldPoint(Boss->GetWeakPointLocation());
	}
	else if (Step == ETentacleStep::Flank)
	{
		Capture(TEXT("Flank.png"));
		Shoot(2000.f);
		Test->TestTrue(TEXT("Defeated through the tongue"), Boss->IsDefeated());
		Boss->Tick(.05f);
		Test->TestTrue(TEXT("Tongue stays out as the body collapses"), Boss->GetWeakPointLocation().Y > 445.);
		Boss->SetActorTickEnabled(true);
		Boss->Tick(1.65f);
		ArenaTests::CheckRemains(*Test, *Boss);
	}
	else if (Step == ETentacleStep::Remains)
	{
		Capture(TEXT("Remains.png"));
		ArenaTests::CheckRemains(*Test, *Boss);
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, false);
		ArenaTests::CheckDrop(*Test,*PC,*Mode->Bounty);
	}
	else if (Step == ETentacleStep::Approach)
	{
		ArenaTests::Approach(*Test,*PC,*Mode->Bounty);
	}
	else if (Step == ETentacleStep::Reward)
	{
		Capture(TEXT("Reward.png"));
		ArenaTests::CheckOpen(*Test,*PC,*Mode->Bounty);
		ArenaTests::CheckRemains(*Test,*Boss);
		PC->ResetIgnoreLookInput();
		Mode->ReturnToHub();
		Test->TestTrue(TEXT("The previous coffer is gone"),Mode->Bounty->IsHidden() && !Mode->Bounty->IsOpen());
		CheckKit();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTentacleArenaPlay,"TunaSweeper.TentacleArena.Play",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTentacleArenaPlay::RunTest(const FString& Parameters)
{
	if (!GEditor || GEditor->PlayWorld ||
		!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/TentacleBossTest.umap"),false,true)) return false;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	for (int32 I = 0; I < int32(ETentacleStep::Count); ++I)
	{
		const ETentacleStep Step = ETentacleStep(I);
		const bool bWaitForCamera = Step == ETentacleStep::Landing || Step == ETentacleStep::Rest || Step == ETentacleStep::Surge || Step == ETentacleStep::Reward;
		const float Delay = bWaitForCamera ? 1.6f : Step == ETentacleStep::Roar ? .13f : Step == ETentacleStep::Strike ? .26f : .54f;
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
		ADD_LATENT_AUTOMATION_COMMAND(FTentacleStep(this,Step));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
