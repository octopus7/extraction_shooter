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
#include "Sound/SoundWave.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Environment/NearbyWaterReflection.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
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
		int32 Beats = 0;
		float LastWeight = 0;
		float StepPeak = 0;
		// Cross the yaw seam in the first idle phase. Read the skinned mesh
		// rather than the planner, so idle movement cannot hide foot sliding.
		for (int32 Frame=1; Frame<=62; ++Frame)
		{
			Player.SetActorLocation(Start.RotateAngleAxis(FMath::Min(42.,Frame*1.1),FVector::UpVector));
			Boss.Tick(1.f/60.f);
			const float Weight = Boss.GetFootfall();
			FVector Focus = FVector::ZeroVector;
			FRotator View = FRotator::ZeroRotator;
			float Distance = 0;
			Boss.ApplyCameraImpacts(Focus,View,Distance);
			StepPeak = FMath::Max(StepPeak,Distance);
			if (Weight>0 && LastWeight<=0) ++Beats;
			LastWeight = Weight;
			if (!Planted && !Raised) Test.TestEqual(TEXT("A turn starts without a false stomp"),Weight,0.f);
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
		Test.TestTrue(TEXT("Weight transfers per tripod, not six simultaneous shakes"),Beats>=2 && Beats<=3);
		Test.TestTrue(TEXT("Footfalls retain the lighter camera impulse"),StepPeak>8.f && StepPeak<=23.1f);
		Test.TestTrue(TEXT("Planted tips do not follow the shoulder or idle sway"), Slip < .1);
		Player.SetActorLocation(Start);
	}
}

enum class ETentacleStep : uint8
{
	Landing, Path, Roar, Rest, Windup, Strike, Unfold, TongueBurst, Opened, Retract, Recovered,
	Fan, Portrait, Surge, RollStart, Rolling, Bank, Shell, Shatter, Regrow, Restored,
	Eyes, HalfRed, AllRed, FirstVolley, Stagger, WeakVolley, Flank, Remains, Approach, Reward, Count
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
	ArenaCapture::ApplyViewOverrides(*PC);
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
	auto Music = [Mode](FName Name) -> UAudioComponent*
	{
		for (auto* Audio : TInlineComponentArray<UAudioComponent*>(Mode))
			if (Audio->GetFName()==Name) return Audio;
		return nullptr;
	};
	auto CheckMusic = [&](FName Name)
	{
		const auto* Audio = Music(Name);
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(FString::Printf(TEXT("Arena cue %s is playing"),*Name.ToString()), Audio && Audio->IsPlaying());
	};
	auto RifleKey = [PC](FKey Key, EInputEvent Event)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.f : 1.f, 1));
	};
	// Inspect the actual iris colours rather than the shuffled order in the rig.
	auto Bloodshot = [&](int32& RedSamples)
	{
		RedSamples = 0;
		int32 Mask = 0;
		auto* Mantle = Part(TEXT("Mantle"));
		const auto* Section = Mantle ? Mantle->GetProcMeshSection(1) : nullptr;
		if (!Section) return Mask;
		for (const auto& V : Section->ProcVertexBuffer)
		{
			if (V.UV3.Y != 0. || V.Color.R < 48 || V.Color.R <= V.Color.G*5) continue;
			Mask |= 1 << int32(V.UV3.X);
			++RedSamples;
		}
		return Mask;
	};
	auto Shoot = [&](float Damage, float Lateral = 0.f)
	{
		FHitResult Hit;
		const FVector Target = Boss->GetActorLocation() + FVector(0, Lateral, 110);
		const FVector Direction = (Target - Player->GetActorLocation()).GetSafeNormal2D();
		World->LineTraceSingleByChannel(Hit, Target - Direction * 800, Target, TunaSweeperCollisionChannels::Projectile,
			FCollisionQueryParams(NAME_None,false,Player));
		if (!Test->TestTrue(TEXT("Projectile trace hits boss"),Hit.GetActor() == Boss)) return 0.f;
		const auto Response = ITunaSweeperImpactResponseProvider::Execute_GetImpactResponse(Boss,Hit);
		Test->TestTrue(TEXT("Shell and tongue both suppress generic impact particles"),
			Response.bSuppressDecal && Response.EffectScaleMultiplier == 0.f);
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
	// Rotate to an intact rock for the second volley / wave / ambush chain.
	const bool bSecond = Step==ETentacleStep::Portrait || Step==ETentacleStep::Surge;
	const FVector Cover = (bSecond ? FVector(545,762,0) : FVector(-480,795,0)).GetSafeNormal()*1160 + FVector(0,0,100);
	const FVector OpenWater(-870,0,100);
	const FVector Pier(-480,795,112);
	auto PillarAt = [&](FVector Center) -> AActor*
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(World,TEXT("MirePillar"),Found);
		for (auto* Rock : Found)
			if (FVector::Dist2D(Rock->GetActorLocation(),Center)<2.) return Rock;
		return nullptr;
	};
	auto HasCover = [&](ECollisionChannel Channel)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(NAME_None,false,Boss);
		Params.AddIgnoredActor(Player);
		World->LineTraceSingleByChannel(Hit,Pier*.55+FVector(0,0,50),Pier*1.22,Channel,Params);
		return Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MirePillar"));
	};
	auto Focus = [&](FVector Subject, double Range)
	{
		auto* Camera = World->SpawnActor<ACameraActor>();
		const FVector Eye = Subject + FVector(-Range,-.21*Range,Range*.83);
		Camera->SetActorLocationAndRotation(Eye,(Subject-Eye).Rotation());
		Camera->GetCameraComponent()->SetFieldOfView(48.f);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		PC->SetViewTarget(Camera);
	};
	auto MissVolley = [&]()
	{
		Player->SetActorLocation(OpenWater);
		Boss->Tick(1.3f);
		Boss->Tick(1.10f); // All three pods have fired. Leave the locked line.
		Player->SetActorLocation(FVector(-1100,180,100));
		Boss->Tick(.05f);
		Boss->Tick(1.51f);
	};
	auto RollingPosition = [&](int32 Index, FVector& Point)
	{
		auto* Seeds = Part(TEXT("Seeds"));
		// Each projectile owns three fixed sections for flight, burst and rolling.
		auto* Section = Seeds && Seeds->IsVisible() ? Seeds->GetProcMeshSection(3 * Index + 2) : nullptr;
		if (!Section || !Section->bSectionVisible || Section->ProcVertexBuffer.IsEmpty()) return false;
		Point = Section->ProcVertexBuffer[0].Position;
		return true;
	};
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
	auto Churning = [&]() { return VisibleVertices(TEXT("GroundMotion"),TEXT("M_ArenaDrift"))>0; };
	auto HasPinkArrow = [&]()
	{
		auto* Motion = Part(TEXT("GroundMotion"));
		if (!Motion || !Motion->IsVisible() || !Motion->GetProcMeshSection(0)) return false;
		return Motion->GetProcMeshSection(0)->ProcVertexBuffer.ContainsByPredicate([](const FProcMeshVertex& V)
		{
			return V.Color.R>230 && V.Color.G<70 && V.Color.B>90 && V.Color.A>40 && !V.Position.IsNearlyZero();
		});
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
		auto BoilingAtCover = [&]()
		{
			if (!Churning() || !Ring || Ring->IsVisible()) return false;
			const auto& Vertices = Part(TEXT("GroundMotion"))->GetProcMeshSection(0)->ProcVertexBuffer;
			// The projected shadow moves. The second, submerged patch stays at the locked site.
			return Vertices.Num()>=8 && FVector::Dist2D((Vertices[4].Position+Vertices[6].Position)*.5,Cover)<1;
		};
		if (!Test->TestTrue(TEXT("Two consecutive uses of cover warn at the player's feet"),
			BoilingAtCover() &&
			Arm && Arm->GetProcMeshSection(0))) return;
		const auto Tip = [Arm]() { return Arm->GetProcMeshSection(0)->ProcVertexBuffer.Last().Position; };
		Test->TestTrue(TEXT("Wrist travels underwater during the boil"), Tip().Z < -48);
		if (bEscape) Player->SetActorLocation(Cover-FVector(240,0,0));
		Boss->Tick(.46f);
		Test->TestTrue(TEXT("The boil stays fixed even if the player leaves"),BoilingAtCover());
		Test->TestEqual(TEXT("No damage throughout the escape window"),Vitals->GetVitalsState().Health,Before.Health);
		Boss->Tick(.34f);
		Test->TestTrue(TEXT("The diving wrist breaks the surface behind the pillar"),
			!Churning() && !Ring->IsVisible() && Tip().Z > 300 && FVector::Dist2D(Tip(),Cover) < 165);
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
		int32 Hits = 0;
		uint8 Falling = 0, Left = 0, Right = 0;
		bool bPreview = false, bPink = false;
		FVector Previous[3] = {FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
		const FVector Forward = Player->GetActorLocation().GetSafeNormal2D();
		for (int32 Frame=0; Frame<16; ++Frame)
		{
			Hits += CountHits(1);
			if (!bCovered || !Seeds) continue;
			bPreview |= Churning();
			bPink |= HasPinkArrow();
			for (int32 I=0; I<3; ++I)
			{
				FVector P;
				if (RollingPosition(I,P))
				{
					if ((P | Forward) < 854.) continue;
					const double Offset = (Forward ^ P).Z;
					if (Offset < -75.) Left |= 1 << I;
					if (Offset > 75.) Right |= 1 << I;
				}
				else if (const auto* Flight = Seeds->GetProcMeshSection(3*I); Flight && Flight->bSectionVisible)
				{
					P = Flight->SectionLocalBox.GetCenter();
					if (Previous[I].Z - P.Z > 12. && FVector::Dist2D(Previous[I],P) < 20.) Falling |= 1 << I;
					Previous[I] = P;
				}
			}
		}
		Test->TestEqual(bCovered ? TEXT("The pillar protects its centre line") : TEXT("Three separate seed impacts"),
			Hits, bCovered ? 0 : 3);
		if (bCovered)
		{
			Test->TestEqual(TEXT("Every blocked seed drops down the face"),int32(Falling),7);
			Test->TestTrue(TEXT("A blocked seed shows its path beside the pillar"),bPreview);
			Test->TestEqual(TEXT("Only farming uses a pink arrow"),bPink,
				GI->IsActiveSaveSlotDifficultySelected() && GI->GetActiveSaveSlotDifficultyStage()==1);
			Test->TestTrue(TEXT("The volley rounds both sides of the rock"),Left && Right && (Left|Right)==7);
		}
		else Test->TestTrue(TEXT("Direct hits consume all seeds"), Seeds && !Seeds->IsVisible());
	};
	auto CheckMint = [&](bool bCovered)
	{
		Boss->Tick(1.3f);
		Boss->Tick(.7f);
		Test->TestTrue(TEXT("Mint spray stirs the water without a painted arc"),Churning() && !Part(TEXT("MintWarning"))->IsVisible());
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
		auto* JetAudio = Sound(TEXT("JetAudio"));
		Test->TestTrue(TEXT("Spray has a dedicated intake and release"),JetAudio && JetAudio->GetSound() &&
			JetAudio->GetSound()->GetFName()==TEXT("SW_MireJet") &&
			FMath::IsNearlyEqual(JetAudio->GetSound()->GetDuration(),4.1f,.01f));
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
		Test->TestTrue(TEXT("Mire entry dims the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),.18f));
		for (const TCHAR* Id : {TEXT("SW_MireSeedLaunch"), TEXT("SW_MireSeedSplash"), TEXT("SW_MireSeedBounce"), TEXT("SW_MireJet")})
		{
			const auto* Clip = LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Environment/Tentacle/Audio/%s.%s"),Id,Id));
			Test->TestTrue(FString::Printf(TEXT("%s is a non-looping short cue"),Id),
				Clip && !Clip->IsLooping() && Clip->GetDuration()>.15f && Clip->GetDuration()<4.2f);
		}
		for (FName Name : {FName(TEXT("EntryMusic")),FName(TEXT("BattleMusic")),FName(TEXT("VictoryMusic")),FName(TEXT("RewardMusic"))})
		{
			auto* Audio = Music(Name);
			auto* Clip = Audio ? Cast<USoundWave>(Audio->GetSound()) : nullptr;
			const bool bBattle = Name == TEXT("BattleMusic");
			if (!Test->TestTrue(TEXT("Score loads silently with only the battle looping"),
				Clip && !Audio->IsPlaying() && Clip->IsLooping()==bBattle)) continue;
			if (!bBattle) continue;
			TArray<uint8> PCM;
			uint32 Rate = 0;
			uint16 Channels = 0;
			if (Test->TestTrue(TEXT("Loop is native stereo PCM with no codec padding"),
				Clip->GetSoundAssetCompressionType()==ESoundAssetCompressionType::PCM &&
				Clip->GetImportedSoundWaveData(PCM,Rate,Channels) && Channels==2 && Rate==48000 && PCM.Num()>48000*60*4))
			{
				const int16* Data = reinterpret_cast<const int16*>(PCM.GetData());
				for (int32 I=0; I<2; ++I)
					Test->TestTrue(TEXT("The wrap is continuous in each channel"),FMath::Abs(Data[I]-Data[PCM.Num()/2-2+I]) < 1500);
			}
		}
		CheckKit();
		Capture(TEXT("Entry.png"));
		Test->TestTrue(TEXT("No pollution at entry"),Mode->DeathSpill && !Mode->DeathSpill->IsVisible());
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
		CheckMusic(TEXT("EntryMusic"));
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
		auto* StepSound = Sound(TEXT("FootAudio"));
		Test->TestTrue(TEXT("Landing has a separate one-shot with a low, short impact"),
			StepSound && StepSound->GetSound() && !StepSound->GetSound()->IsLooping() &&
			StepSound->GetSound()->GetDuration()<.7f && Boss->GetFootfall()>.2f);
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("Contact starts the thud"),StepSound && StepSound->IsPlaying());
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
		Test->TestEqual(TEXT("No lingering arm shake at the belly landing"),Boss->GetFootfall(),0.f);
		Boss->Tick(.56f);
		Test->TestTrue(TEXT("Spray clears before the roar"), !Spray->IsVisible() && Boss->GetEntranceTime()<0);
		ArenaTests::StartRoar(*Test, *Mode, 0.f);
	}
	else if (Step == ETentacleStep::Roar)
	{
		Capture(TEXT("Roar.png"));
		ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 203.f, true);
		ArenaTests::FinishRoar(*Test, *Mode);
		CheckMusic(TEXT("BattleMusic"));
		Test->TestEqual(TEXT("The roar itself deals no damage"), Player->GetVitalsComponent()->GetVitalsState().Health, 100.f);
	}
	else if (Step == ETentacleStep::Rest)
	{
		Test->TestTrue(TEXT("Mire seal restores the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),1.f));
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
		auto* Face = Part(TEXT("Mantle"));
		auto* Jaw = Face ? Face->GetProcMeshSection(3) : nullptr;
		if (!Test->TestTrue(TEXT("Throat and teeth are articulated together"),Jaw && Jaw->ProcVertexBuffer.Num()>130)) return true;
		const auto& Points = Jaw->ProcVertexBuffer;
		const FVector Tooth = Points.Last().Position;
		const FVector Span = Points.Last(119).Position-Tooth;
		const FVector LipSeam = Points[0].Position;
		Boss->Tick(.51f);
		const FVector Clenched = Points.Last().Position;
		Test->TestTrue(TEXT("The cheek draws in without bending enamel or tearing the seam"),
			!Tooth.Equals(Clenched,6.) && Span.Equals(Points.Last(119).Position-Clenched,.01) &&
			LipSeam.Equals(Points[0].Position,.01));
		Boss->Tick(.2f);
		Test->TestTrue(TEXT("Predator holds still between the tug and release"), Clenched.Equals(Points.Last().Position,.01));
		Boss->Tick(.49f);
		Boss->Tick(.87f);
		Test->TestTrue(TEXT("Idle yields to the attack cue"),Tooth.Equals(Points.Last().Position,.01));
	}
	else if (Step == ETentacleStep::Windup)
	{
		Capture(TEXT("Warning.png"));
		Test->TestTrue(TEXT("The impact stirs the surface"),Churning());
		for (const auto* Mark : TInlineComponentArray<UStaticMeshComponent*>(Boss))
			if (Mark->GetName().StartsWith(TEXT("Warning"))) Test->TestFalse(TEXT("No painted impact disc"),Mark->IsVisible());
		const auto* Vitals = Player->GetVitalsComponent();
		const float Before = Vitals->GetVitalsState().Health;
		auto* Slam = Sound(TEXT("SlamAudio"));
		Test->TestTrue(TEXT("A dedicated low strike layer waits for ground contact"),
			Slam && Slam->GetSound() && !Slam->GetSound()->IsLooping() && !Slam->IsPlaying() &&
			Slam->GetSound()->GetFName()==TEXT("SW_MireSlamWeight"));
		Boss->Tick(.7f);
		Test->TestTrue(TEXT("Standing in impact takes damage"), Vitals->GetVitalsState().Health < Before);
		Test->TestTrue(TEXT("The player gets a direction cue on the active boss HUD"),
			PC->GetHUD() && PC->GetHUD()->bShowOverlays && PC->GetHUD()->PostRenderedActors.Contains(Player));
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("The low strike starts on the damage frame"),Slam && Slam->IsPlaying());
		Boss->Tick(.05f);
		FVector SlamFocus = FVector::ZeroVector;
		FRotator View = FRotator::ZeroRotator;
		float Distance = 0;
		Boss->ApplyCameraImpacts(SlamFocus,View,Distance);
		Test->TestTrue(TEXT("A single slam hits about four times as hard as a full footfall"),
			SlamFocus.X < -49 && SlamFocus.Z < -33 && View.Pitch < -1.1 && Distance>=88.f && Distance<=105.f);
		Mode->Tick(.136f);
		bool bHitWater = false;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			auto* Water = Cast<UProceduralMeshComponent>(It->GetRootComponent());
			if (Water && Water->GetFName()==TEXT("Shallows") && Water->IsMeshSectionVisible(1))
				bHitWater |= Water->GetProcMeshSection(1) && Water->GetProcMeshSection(1)->SectionLocalBox.Max.Z>270.;
		}
		Test->TestTrue(TEXT("An open-water slam raises sheets taller than the player"),bHitWater);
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
		auto* Tongue = Part(TEXT("Proboscis"));
		if (!Test->TestTrue(TEXT("Struck tissue"),Tongue && Tongue->GetProcMeshSection(0))) return true;
		TArray<FVector> Rest;
		const FVector Anchor = Boss->GetWeakPointLocation();
		for (const auto& V : Tongue->GetProcMeshSection(0)->ProcVertexBuffer)
			Rest.Add(V.Position);
		Test->TestEqual(TEXT("Weak point multiplier"), Shoot(10),30.f);
		Boss->Tick(.05f);
		const auto& Posed = Tongue->GetProcMeshSection(0)->ProcVertexBuffer;
		if (!Test->TestEqual(TEXT("The pinch deforms the same mesh"),Posed.Num(),Rest.Num())) return true;
		double Pinch = 0.;
		for (int32 I=0; I<Posed.Num(); ++I)
			if (Posed[I].Color.A>0) Pinch = FMath::Max(Pinch,Rest[I].Z-Posed[I].Position.Z);
		Test->TestTrue(TEXT("The exposed muscle contracts without moving the aim point"),
			Pinch>7. && Anchor.Equals(Boss->GetWeakPointLocation(),4.));
		Boss->Tick(.05f);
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
		auto* Voice = Sound(TEXT("RetortAudio"));
		Test->TestTrue(TEXT("Retort has a dedicated sound"), Voice && Voice->GetSound());
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("The first recovery starts with a breath"), Voice && Voice->IsPlaying());
		const auto* Face = Part(TEXT("Mantle"));
		if (!Test->TestNotNull(TEXT("Recovering head"),Face)) return true;
		const float Before = Player->GetVitalsComponent()->GetVitalsState().Health;
		Boss->Tick(.22f);
		const FRotator Gather = Face->GetRelativeRotation();
		Test->TestEqual(TEXT("No camera impulse on inhale"), Mode->GetRoarShake(), 0.f);
		Boss->Tick(.20f);
		const FRotator Shout = Face->GetRelativeRotation();
		Test->TestTrue(TEXT("Head whips across and up into the roar"),
			FMath::FindDeltaAngleDegrees(Gather.Yaw,Shout.Yaw)>20. && Shout.Pitch>Gather.Pitch+20.);
		Test->TestTrue(TEXT("The vocal peak launches the pressure front"), Mode->GetRoarShake()>.6f);
		Test->TestEqual(TEXT("The retort does not deal damage"),Player->GetVitalsComponent()->GetVitalsState().Health,Before);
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
		Test->TestTrue(TEXT("Three separate frothing patches"),Churning());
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
		const FVector Sheltered = Player->GetActorLocation();
		Boss->Tick(.82f);
		Test->TestTrue(TEXT("Cover stops suction"),Player->GetActorLocation().Equals(Sheltered));
		Boss->Tick(2.01f);
		const auto* SurgeAudio = Sound(TEXT("SurgeAudio"));
		if (World->AllowAudioPlayback() && World->GetAudioDeviceRaw())
			Test->TestTrue(TEXT("Wave sound accompanies the moving crest"), SurgeAudio && SurgeAudio->IsPlaying());
		TInlineComponentArray<UProceduralMeshComponent*> Parts(Boss);
		Test->TestTrue(TEXT("The shockwave reaches the pillars"), Parts.ContainsByPredicate(
			[](const UProceduralMeshComponent* Part) { return Part->GetFName() == TEXT("Crest") && Part->IsVisible(); }));
	}
	else if (Step == ETentacleStep::Surge)
	{
		Test->TestTrue(TEXT("Moving breaker uses the foam crest"),VisibleVertices(TEXT("Crest"),TEXT("M_MireBreaker"))>0);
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
			// Bait this strike away from the already worn test pillar.
			Player->SetActorLocation(FVector(0,-870,100));
			Boss->Tick(1.3f);
			Player->SetActorLocation(OpenWater);
			Boss->Tick(1.5f);
			auto CameraPush = [Boss]()
			{
				FVector SlamFocus = FVector::ZeroVector;
				FRotator View = FRotator::ZeroRotator;
				float Distance = 0;
				Boss->ApplyCameraImpacts(SlamFocus,View,Distance);
				return Distance;
			};
			Test->TestTrue(TEXT("A dodged slam still strikes once, even for a fan"),
				CameraPush()>60.f && CameraPush()<85.f);
			Boss->Tick(.155f);
			Test->TestTrue(TEXT("A smaller return follows the drop"),CameraPush() < -15.f && CameraPush() > -45.f);
			Boss->Tick(.34f);
			// A supporting arm may plant again once the slam has settled.
			Test->TestEqual(TEXT("Only ordinary footfalls affect the view after the slam"),
				CameraPush(),23.f*Boss->GetFootfall());
			Boss->Tick(.355f);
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
		auto* Current = IConsoleManager::Get().FindConsoleVariable(TEXT("ts.Mire.Current"));
		if (!Test->TestNotNull(TEXT("Current intensity control"), Current)) return true;
		const float SavedCurrent = Current->GetFloat();
		Current->SetWithCurrentPriority(1.f);
		const double Start = Player->GetActorLocation().Size2D();
		for (int32 Frame = 0; Frame < 8; ++Frame) Boss->Tick(.1f);
		const FVector Pulled = Player->GetActorLocation();
		Test->TestTrue(TEXT("The rising swell draws the player in"),Pulled.Size2D() < Start-12.);
		Current->SetWithCurrentPriority(0.f);
		Boss->Tick(.3f);
		auto* Crest = Part(TEXT("Crest"));
		Test->TestTrue(TEXT("Turning off drift removes foam and stops movement without losing the crest"),
			Player->GetActorLocation().Equals(Pulled) && Crest && Crest->IsVisible() && !Crest->IsMeshSectionVisible(1));
		Current->SetWithCurrentPriority(1.f);
		for (int32 Frame = 0; Frame < 21; ++Frame) Boss->Tick(.1f);
		Test->TestTrue(TEXT("The passing crest pushes outward"), Player->GetActorLocation().Size2D()>Start+12.);
		Current->SetWithCurrentPriority(SavedCurrent);
		Test->TestTrue(TEXT("Wave hits in open water"),Vitals->GetVitalsState().Health < BeforeWave);
		const float AfterHit = Vitals->GetVitalsState().Health;
		Boss->Tick(.7f);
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
		Mode->Tick(.7f);
		Boss->Tick(.43f);
		Test->TestEqual(TEXT("Later recoveries omit the retort"),Mode->GetRoarShake(),0.f);
		Boss->Tick(.47f);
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
		Test->TestTrue(TEXT("Select farming for an isolated retry"),GI->SetActiveSaveSlotDifficultyStage(1,false));
		// Observe actual launches, including a threshold crossing between shots.
		for (const int32 Expected : {5,7})
		{
			if (!Restart()) return true;
			Boss->Tick(3.6f);
			Boss->Tick(1.53f);
			auto* Health = Boss->FindComponentByClass<UTunaSweeperVitalsComponent>();
			if (!Test->TestNotNull(TEXT("Boss health for burst tiers"),Health)) return false;
			auto State = Health->GetVitalsState();
			State.Health = State.MaxHealth * (Expected == 5 ? .70f : .35f);
			Health->SetVitalsState(State);
			Boss->Tick(1.2f);
			Player->SetActorLocation(FVector(0, -870, 100));
			Boss->Tick(1.5f);
			Boss->Tick(.81f);
			Player->SetActorLocation(OpenWater);
			Boss->Tick(.25f);
			auto* Shots = Part(TEXT("Seeds"));
			if (!Test->TestNotNull(TEXT("Burst mesh"),Shots)) return false;
			int32 Launched = 0;
			for (int32 Frame=0; Frame<21; ++Frame)
			{
				Boss->Tick(.1f);
				if (Frame == 8 && Expected == 5)
				{
					State.Health = State.MaxHealth * .30f;
					Health->SetVitalsState(State);
				}
				if (!Shots->IsVisible()) continue;
				for (int32 Slot=0; Slot<Shots->GetNumSections(); Slot+=3)
					if (Shots->IsMeshSectionVisible(Slot)) Launched |= 1 << (Slot/3);
			}
			Test->TestEqual(TEXT("Health locks the ordered dorsal burst at commitment"),Launched,(1<<Expected)-1);
		}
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
		Test->TestEqual(TEXT("Farming preserves all three impact guides"),Warnings(),3);
		Test->TestFalse(TEXT("Farming does not double up ground effects"),Churning());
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
	else if (Step == ETentacleStep::RollStart)
	{
		Boss->SetActorTickEnabled(false);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(3.6f);
		Boss->Tick(1.53f);
		Boss->Tick(1.15f);
		Player->SetActorLocation(FVector(-600,0,100));
		Boss->Tick(1.5f);
		Boss->Tick(.81f);
		MissVolley();
		FVector A, B;
		Test->TestTrue(TEXT("Dodged seeds roll apart across the water during recovery"),
			RollingPosition(0,A) && RollingPosition(1,B) && A.Y < -190 && B.Y > 190 &&
			FMath::Abs(A.Z - 27.) < 5 && FMath::Abs(B.Z - 27.) < 5);
	}
	else if (Step == ETentacleStep::Rolling)
	{
		Capture(TEXT("Rolling.png"));
		uint8 Reflected = 0;
		bool bArrowBeforeBank = false;
		FVector Last[3], Direction[3];
		for (int32 Frame = 0; Frame <= 23; ++Frame)
		{
			if (Frame) Boss->Tick(.04f);
			if (!Reflected) bArrowBeforeBank |= HasPinkArrow();
			for (int32 I = 0; I < 3; ++I)
			{
				FVector Now;
				if (!RollingPosition(I,Now))
				{
					if (Frame < 2) Test->AddError(TEXT("A missed shot failed to reach the water"));
					Last[I] = Direction[I] = FVector::ZeroVector;
					continue;
				}
				if (Frame == 1) Direction[I] = (Now - Last[I]).GetSafeNormal2D();
				if (Frame > 2 && !Direction[I].IsNearlyZero() &&
					((Now - Last[I]).GetSafeNormal2D() | Direction[I]) < .6)
					Reflected |= 1 << I;
				Last[I] = Now;
			}
		}
		Test->TestTrue(TEXT("Both outside seeds deflect at the bank and the inside seed at the pillar"),Reflected == 7);
		Test->TestTrue(TEXT("The pink guide precedes the first bank"),bArrowBeforeBank);
		Test->TestFalse(TEXT("Spent rebounds have no guide"),HasPinkArrow());
	}
	else if (Step == ETentacleStep::Bank)
	{
		Capture(TEXT("Rebound.png"));
		Test->TestTrue(TEXT("The next jet telegraph overlaps the last rolling seeds"),
			VisibleVertices(TEXT("MintWarning"),TEXT("M_MintWindup")) > 0);
		auto* Seeds = Part(TEXT("Seeds"));
		const auto* Vitals = Player->GetVitalsComponent();
		const float Health = Vitals->GetVitalsState().Health;
		Test->TestTrue(TEXT("Roll still active at guard break"),Seeds && Seeds->IsVisible());
		Test->TestEqual(TEXT("Stagger during the roll"),Shoot(180.f),180.f);
		Test->TestTrue(TEXT("Stagger removes the rolling hazard immediately"),Seeds && !Seeds->IsVisible());
		Boss->Tick(1.1f);
		Boss->Tick(4.9f);
		Test->TestTrue(TEXT("No seeds or residual hits while tongue is exposed"),
			Boss->IsExposed() && Seeds && !Seeds->IsVisible() && Vitals->GetVitalsState().Health == Health);
		Boss->Tick(.2f);
		Boss->Tick(.91f);
		// The jet was committed before the interrupt, so resume at the fan.
		Player->SetActorLocation(Cover);
		Boss->Tick(1.3f); // Fan
		Player->SetActorLocation(OpenWater);
		Boss->Tick(1.5f);
		Boss->Tick(.81f);
		MissVolley();
		FVector Lane;
		if (Test->TestTrue(TEXT("Seeds roll again after recovery"),RollingPosition(1,Lane)))
		{
			const float Before = Vitals->GetVitalsState().Health;
			Player->SetActorLocation(FVector(Lane.X, Lane.Y, 100));
			Boss->Tick(.025f);
			const float Hit = Vitals->GetVitalsState().Health;
			Test->TestTrue(TEXT("Crossing a rolling path consumes the seed"),Hit < Before && !RollingPosition(1,Lane));
			Boss->Tick(.31f);
			Test->TestEqual(TEXT("The same rolling seed cannot hit twice"),Vitals->GetVitalsState().Health,Hit);
		}
		Boss->Tick(1.3f);
		auto* Crest = Part(TEXT("Crest"));
		Test->TestTrue(TEXT("The circular wave starts alone"), Crest && Crest->IsVisible() && Seeds && !Seeds->IsVisible());
		Test->TestTrue(TEXT("Farming retains the high contrast crest"),VisibleVertices(TEXT("Crest"),TEXT("M_Surge"))>0);
		const FVector LastRock(545,762,112);
		auto* Shield = PillarAt(LastRock);
		Player->SetActorLocation(LastRock.GetSafeNormal2D()*1110 + FVector(0,0,100));
		const float BeforeWave = Vitals->GetVitalsState().Health;
		UGameplayStatics::ApplyDamage(Shield,96.f,PC,Player,nullptr);
		Test->TestTrue(TEXT("Worn cover still blocks"), Shield && Shield->GetActorEnableCollision());
		Boss->Tick(2.5f);
		Test->TestTrue(TEXT("No seeds during the travelling wave"), Crest && Crest->IsVisible() && Seeds && !Seeds->IsVisible());
		Boss->Tick(.67f);
		Test->TestTrue(TEXT("The breaking wave spends itself at the rock"),
			Shield && !Shield->GetActorEnableCollision() && Vitals->GetVitalsState().Health==BeforeWave);
		Test->TestTrue(TEXT("Retry on hard"),GI->SetActiveSaveSlotDifficultyStage(3,false));
		Mode->ReturnToHub();
	}
	else if (Step == ETentacleStep::Shell)
	{
		Boss->SetActorTickEnabled(false);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(3.60f);
		Boss->Tick(1.54f);
		Mode->Tick(1.5f); // Let the breach spray settle before inspecting flesh.
		const auto* Face = Part(TEXT("Mantle"));
		if (!Test->TestNotNull(TEXT("Recoil head"),Face)) return true;
		const FVector Anchor = Boss->GetActorLocation();
		const double Rest = Face->GetRelativeLocation().X;
		const double RestYaw = Face->GetRelativeRotation().Yaw;
		double Recoil = Rest;
		for (int32 Hit=0; Hit<3; ++Hit)
		{
			Test->TestEqual(TEXT("Shell accepts a rifle hit"),Shoot(12.f,120.f),12.f);
			Boss->Tick(.091f);
			if (Hit==0)
			{
				Recoil = Face->GetRelativeLocation().X;
				Test->TestTrue(TEXT("Off-centre impact turns the struck cheek away"),
					FMath::FindDeltaAngleDegrees(RestYaw,Face->GetRelativeRotation().Yaw)>2.);
			}
		}
		Test->TestTrue(TEXT("Rifle impact pushes the head away from the shooter"),Recoil > Rest+20.);
		Test->TestTrue(TEXT("A burst lets the shoulders settle between kicks"),Face->GetRelativeLocation().X < Recoil-16.);
		Test->TestEqual(TEXT("Hit reaction leaves the collision root planted"),Boss->GetActorLocation(),Anchor);
		Test->TestTrue(TEXT("Only blue mantle fragments appear on a shell hit"),
			VisibleVertices(TEXT("Flesh"),TEXT("M_AbyssSkin"))>0 && !Part(TEXT("TongueNectar"))->IsVisible());
		Focus(FVector(-220,0,143),950.);
	}
	else if (Step == ETentacleStep::Shatter)
	{
		Capture(TEXT("Flesh.png"));
		Boss->Tick(1.3f);
		Boss->Tick(.24f);
		Test->TestTrue(TEXT("Hard also uses physical cues"),Churning());
		Test->TestFalse(TEXT("Detached flesh settles in the water"),Part(TEXT("Flesh"))->IsVisible());
		Mode->SetActorTickEnabled(false);
		Focus(Pier,674.);
		auto* Rock = PillarAt(Pier);
		Test->TestTrue(TEXT("Retry restores cover"),Rock && HasCover(ECC_Pawn) && HasCover(TunaSweeperCollisionChannels::Projectile));
		UStaticMeshComponent* Stone = nullptr;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			auto* Mesh = It->GetStaticMeshComponent();
			if (Mesh && Mesh->GetStaticMesh() && FVector::Dist2D(Mesh->GetComponentLocation(),Pier)<2.
				&& Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("SM_WardenPillar")))
			{
				Stone = Mesh;
				break;
			}
		}
		if (!Test->TestNotNull(TEXT("Visible cover mesh"),Stone)) return true;
		const FTransform Rest = Stone->GetComponentTransform();
		auto* Cracks = Stone->GetOwner()->FindComponentByClass<UProceduralMeshComponent>();
		if (!Test->TestTrue(TEXT("New cover has a clean surface"),
			Cracks && !Cracks->IsVisible() && Cracks->GetAttachParent()==Stone)) return true;
		for (int32 Stage=0; Stage<3; ++Stage)
		{
			const float Damage[] = {32.f,30.f,23.f};
			UGameplayStatics::ApplyDamage(Rock,Damage[Stage],PC,Player,nullptr);
			const auto* Section = Cracks->GetProcMeshSection(Stage);
			Test->TestTrue(TEXT("The same fissure spreads through three stages"),
				Cracks->IsVisible() && Cracks->IsMeshSectionVisible(Stage) && Section &&
				!Section->ProcIndexBuffer.IsEmpty() && (!Stage || !Cracks->IsMeshSectionVisible(Stage-1)));
		}
		Mode->Tick(.03f);
		Test->TestTrue(TEXT("Cracks follow the stone"),Cracks->GetComponentTransform().Equals(Stone->GetComponentTransform()));
		const FTransform First = Stone->GetComponentTransform();
		Mode->Tick(.04f);
		const FTransform Second = Stone->GetComponentTransform();
		Mode->Tick(.05f);
		const FTransform Seated = Stone->GetComponentTransform();
		Mode->Tick(.14f);
		Test->TestTrue(TEXT("Stone takes two rigid steps and stops without a rebound"),
			First.GetScale3D().Equals(Rest.GetScale3D()) && Second.GetScale3D().Equals(Rest.GetScale3D()) &&
			Seated.GetScale3D().Equals(Rest.GetScale3D()) && Seated.Equals(Stone->GetComponentTransform()) &&
			FVector::Dist2D(First.GetLocation(),Rest.GetLocation()) > 2. &&
			FVector::Dist2D(Second.GetLocation(),Rest.GetLocation()) > .5 &&
			FVector::Dist2D(Second.GetLocation(),Rest.GetLocation()) < 1.5 &&
			FVector::Dist2D(Seated.GetLocation(),Rest.GetLocation()) < .01 &&
			Seated.GetRotation().Equals(Rest.GetRotation()) && Seated.GetLocation().Z<=Rest.GetLocation().Z);
		Test->TestTrue(TEXT("Chipped pillars remain cover"),HasCover(ECC_Visibility));
		UGameplayStatics::ApplyDamage(Rock,35.f,PC,Player,nullptr);
		Test->TestFalse(TEXT("Cracks disappear with the broken cover"),Cracks->IsVisible());
		Mode->Tick(.21f);
		Test->TestTrue(TEXT("The falling crown retains its full size"),Stone->GetComponentScale().Equals(Rest.GetScale3D())
			&& Stone->GetComponentLocation().Z<Seated.GetLocation().Z);
		Test->TestTrue(TEXT("Broken stone clears player, shot and spray queries"),
			!HasCover(ECC_Pawn) && !HasCover(ECC_Visibility) && !HasCover(TunaSweeperCollisionChannels::Projectile));
	}
	else if (Step == ETentacleStep::Regrow)
	{
		Capture(TEXT("Shatter.png"));
		Mode->Tick(1.3f);
		Test->TestFalse(TEXT("Cover remains broken after debris sinks"),HasCover(ECC_Pawn));
		Player->SetActorLocation(Pier);
		Mode->Tick(10.8f);
		Test->TestFalse(TEXT("Regrowth waits for the occupied space to clear"),HasCover(ECC_Pawn));
		Player->SetActorLocation(OpenWater);
		Mode->Tick(1.44f);
		Test->TestFalse(TEXT("No invisible collision while stone is rising"),HasCover(ECC_Pawn));
	}
	else if (Step == ETentacleStep::Restored)
	{
		Capture(TEXT("Regrow.png"));
		Mode->Tick(.61f);
		Test->TestTrue(TEXT("A new pillar shields against players, bullets and jet traces"),
			HasCover(ECC_Pawn) && HasCover(ECC_Visibility) && HasCover(TunaSweeperCollisionChannels::Projectile));
		UGameplayStatics::ApplyDamage(PillarAt(Pier),85.f,PC,Player,nullptr);
		Test->TestTrue(TEXT("Regrown stone has fresh durability"),HasCover(ECC_Pawn));
		Test->TestTrue(TEXT("Resume on normal"),GI->SetActiveSaveSlotDifficultyStage(2,false));
		PC->SetViewTarget(Mode->ArenaCamera);
		Mode->SetActorTickEnabled(true);
		Mode->ReturnToHub();
	}
	else if (Step == ETentacleStep::Eyes)
	{
		Boss->SetActorTickEnabled(false);
		Player->SetActorLocation(OpenWater);
		Boss->Tick(3.6f);
		Boss->Tick(1.53f);
		Boss->Tick(.10f);
		auto* Portrait = World->SpawnActor<ACameraActor>();
		const FVector Eye(-935,0,1110);
		Portrait->SetActorLocationAndRotation(Eye,(FVector(-64,0,307)-Eye).Rotation());
		Portrait->GetCameraComponent()->SetFieldOfView(40);
		Portrait->GetCameraComponent()->SetConstraintAspectRatio(false);
		PC->SetViewTarget(Portrait);
		int32 Samples, Partial;
		Test->TestEqual(TEXT("A new attempt starts with four golden irises"),Bloodshot(Samples),0);
		Shoot(45.f);
		Boss->Tick(.09f);
		const int32 First = Bloodshot(Partial);
		Boss->Tick(.13f);
		Test->TestTrue(TEXT("The first iris reddens progressively"),
			FMath::CountBits(First) == 1 && Bloodshot(Samples) == First && Samples > Partial);
		Shoot(45.f);
		Boss->Tick(.21f);
		Test->TestTrue(TEXT("Half a break colours exactly two eyes"),FMath::CountBits(Bloodshot(Samples)) == 2);
	}
	else if (Step == ETentacleStep::HalfRed)
	{
		Capture(TEXT("HalfRed.png"));
		Shoot(90.f);
		Boss->Tick(.41f);
	}
	else if (Step == ETentacleStep::AllRed)
	{
		Capture(TEXT("AllRed.png"));
		int32 Samples;
		Test->TestEqual(TEXT("Full break colours every iris"),Bloodshot(Samples),15);
		Boss->Tick(.65f);
		int32 Order[3];
		for (int32 I=2; I>=0; --I)
		{
			Boss->Tick(1.25f);
			Order[I] = Bloodshot(Samples);
			Test->TestTrue(TEXT("One iris recovers per quarter of the exposed interval"),
				FMath::CountBits(Order[I]) == I+1);
		}
		Boss->Tick(1.26f);
		Boss->Tick(.43f);
		Test->TestTrue(TEXT("Restarting the encounter rearms the retort"),Mode->GetRoarShake()>.6f);
		Boss->Tick(.48f);
		Test->TestEqual(TEXT("Recovery restores the original iris pigments"),Bloodshot(Samples),0);
		for (int32 I=0; I<3; ++I)
		{
			Shoot(45.f);
			Boss->Tick(.21f);
			Test->TestEqual(TEXT("The next break uses the same order within an attempt"),Bloodshot(Samples),Order[I]);
		}
		PC->SetViewTarget(Mode->ArenaCamera);
		Mode->ReturnToHub();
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
		// Loading the first casing can consume the wall-clock delay before
		// the first live round has travelled the distance to the shell.
		if (Boss->GetStaggerFraction() <= 0.f && GetCurrentRunTime() < 2.) return false;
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
		CheckMusic(TEXT("VictoryMusic"));
		Boss->Tick(.05f);
		Test->TestTrue(TEXT("Tongue stays out as the body collapses"), Boss->GetWeakPointLocation().Y > 445.);
		Boss->SetActorTickEnabled(true);
		Boss->Tick(1.65f);
		ArenaTests::CheckRemains(*Test, *Boss);
		auto* Spill = Mode->DeathSpill.Get();
		if (!Test->TestTrue(TEXT("The corpse releases a non-blocking liquid layer"),Spill && Spill->IsVisible() &&
			Spill->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Spill->GetMaterial(0) &&
			Spill->GetMaterial(0)->GetFName()==TEXT("M_MireSpill") && Spill->GetProcMeshSection(0))) return true;
		// Measure actual film triangles in the water plane. Exclude airborne
		// streams and foam, which travel faster than the edge of the slick.
		auto Area = [Spill]()
		{
			const auto& Section = *Spill->GetProcMeshSection(0);
			const auto& V = Section.ProcVertexBuffer;
			const auto& Indices = Section.ProcIndexBuffer;
			double Total = 0.;
			for (int32 I=0; I<Indices.Num(); I+=3)
			{
				const auto& A = V[Indices[I]];
				if (A.Color.R != 128) continue;
				Total += FMath::Abs(((V[Indices[I+1]].Position-A.Position) ^ (V[Indices[I+2]].Position-A.Position)).Z)*.5;
			}
			return Total;
		};
		Mode->Tick(.5f);
		const double Rush = Area();
		Mode->Tick(.5f);
		const double Seep = Area();
		Mode->Tick(3.5f);
		const double Full = Area();
		// A 55 percent radius covers about 30 percent of the original area.
		Test->TestTrue(TEXT("The settled film has the requested scale"),FMath::IsNearlyEqual(
			FMath::Sqrt(Full/UE_DOUBLE_PI),808.*.55,23.));
		Test->TestTrue(TEXT("The first half second covers most of the final area and the front slows"),
			Rush > Full*.5 && Rush < Seep && Seep < Full && Seep-Rush > (Full-Seep)/7.);
		const auto Mark = Spill->GetProcMeshSection(0)->ProcVertexBuffer[0].Color.G;
		Mode->Tick(.55f);
		Test->TestTrue(TEXT("The surface is still moving after the corpse stops"),
			Spill->GetProcMeshSection(0)->ProcVertexBuffer[0].Color.G!=Mark && FMath::Abs(Area()-Full)<Full*.05);
		Mode->Tick(6.65f);
		Test->TestTrue(TEXT("One full cycle preserves the settled shoreline"),
			FMath::Abs(Area()-Full)<Full*.001 && FMath::Abs(Spill->GetProcMeshSection(0)->ProcVertexBuffer[0].Color.G-Mark)<=1);
	}
	else if (Step == ETentacleStep::Remains)
	{
		Test->TestTrue(TEXT("Mire victory dims the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),.18f));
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
		CheckMusic(TEXT("RewardMusic"));
		Test->TestTrue(TEXT("The spill persists while looting"),Mode->DeathSpill->IsVisible());
		ArenaTests::CheckRemains(*Test,*Boss);
		PC->ResetIgnoreLookInput();
		Mode->ReturnToHub();
		Test->TestTrue(TEXT("The previous coffer is gone"),Mode->Bounty->IsHidden() && !Mode->Bounty->IsOpen());
		Test->TestFalse(TEXT("Retry clears the previous spill"),Mode->DeathSpill->IsVisible());
		Test->TestTrue(TEXT("Retry stops all four arena cues"),!TInlineComponentArray<UAudioComponent*>(Mode).ContainsByPredicate(
			[](const UAudioComponent* Track){return Track->IsPlaying();}));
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
		const bool bWaitForCamera = Step == ETentacleStep::Landing || Step == ETentacleStep::Rest || Step == ETentacleStep::Surge ||
			Step == ETentacleStep::Rolling || Step == ETentacleStep::Reward;
		const float Delay = bWaitForCamera ? 1.6f : Step == ETentacleStep::Roar ? .13f : Step == ETentacleStep::Strike ? .26f : .54f;
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
		ADD_LATENT_AUTOMATION_COMMAND(FTentacleStep(this,Step));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
