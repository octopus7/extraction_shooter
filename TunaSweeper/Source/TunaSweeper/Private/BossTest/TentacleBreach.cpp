#include "TentacleBreach.h"

#include "MireWake.h"
#include "ProceduralMeshComponent.h"

namespace Breach
{
	// First two arms reach towards the player. The outside and rear pairs
	// follow in counterpoint, closing the silhouette around the empty pool.
	constexpr float Starts[] = { .04f, .16f, .34f, .26f, .46f, .54f };
	constexpr float Swing = .66f;
	constexpr float Release = 1.68f;
	constexpr float Land = 1.89f;
	// Control points from the submerged upper arm out to the curled hook.
	// X faces the player, Y runs out to the side, Z=0 is the surface.
	const FVector Hooks[][6] = {
		{{143,227,-238}, {202,302,-59}, {222,425,189}, {215,467,407}, {226,342,508}, {282,210,420}},
		{{-61,255,-201}, {-63,398,-41}, {-50,534,165}, {-21,619,342}, {153,669,445}, {274,621,387}},
		{{-145,193,-218}, {-214,272,-54}, {-288,334,67}, {-340,366,183}, {-367,324,264}, {-372,221,241}}
	};
	// The last two points stay in place as the inner joints take the load.
	const FVector Feet[][6] = {
		{{140,239,174}, {232,359,236}, {363,388,171}, {489,337,54}, {583,278,9}, {644,347,-5}},
		{{-46,327,265}, {32,456,323}, {130,553,235}, {114,686,86}, {28,747,18}, {-67,697,-5}},
		{{-202,202,207}, {-290,325,257}, {-383,408,166}, {-482,404,69}, {-549,315,9}, {-509,219,-8}}
	};

	float Beat(float T, float In, float Peak, float End)
	{
		return FMath::SmoothStep(In,Peak,T) * (1.f-FMath::SmoothStep(Peak,End,T));
	}
}

void FTentacleBreach::Begin(float Yaw)
{
	Rotation = FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw));
	Time = -1.f;
}

FVector FTentacleBreach::ToNest(FVector Point, int32 Arm) const
{
	if (Arm%2 == 0) Point.Y *= -1;
	return Rotation.RotateVector(Point);
}

FTentacleBreach::FHead FTentacleBreach::HeadAt(float Elapsed)
{
	using namespace Breach;
	const float Spring = FMath::SmoothStep(1.12f,Crest,Elapsed);
	const float High = Beat(Elapsed,1.31f,Crest,Land);
	const float Down = Beat(Elapsed,Crest,Land,2.19f);
	const float Up = Beat(Elapsed,Land,2.17f,Duration);
	const float Arch = Beat(Elapsed,1.09f,1.48f,1.82f);
	// The face clears the foam looking up. The jaw and tongue follow the
	// weight forward on landing, then a much smaller rebound decays to idle.
	return {
		-608.f*(1.f-Spring) + 151.f*High - 63.f*Down + 17.f*Up,
		-73.f*Arch + 74.f*Down - 14.f*Up,
		26.f*Arch - 12.f*Down + 4.f*Up,
		-9.f*Arch + 6.f*Down - 1.8f*Up,
		.10f*Arch - .085f*Down + .02f*Up,
		FMath::SmoothStep(1.19f,1.47f,Elapsed)
	};
}

float FTentacleBreach::Recoil(float Elapsed)
{
	using namespace Breach;
	float Pulse = 1.55f*Beat(Elapsed,BreakSurface,1.35f,1.71f)
		+ .97f*Beat(Elapsed,1.81f,Land,2.17f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Contact = Starts[i]+Swing;
		Pulse += .29f*Beat(Elapsed,Contact-.05f,Contact,Contact+.125f);
	}
	return Pulse;
}

void FTentacleBreach::Brace(int32 Arm, FVector (&Knots)[7]) const
{
	using namespace Breach;
	const float T = Time-Starts[Arm];
	const float Asymmetry = Arm%2 ? -1.f : 1.f;
	const int32 Pair = Arm/2;
	for (int32 j=0; j<6; ++j)
	{
		const float U = (j+1)/6.f;
		const float Out = FMath::SmoothStep(.11f*(1-U),.365f+.045f*U,T);
		const float Plant = FMath::SmoothStep(.32f+.11f*U,Swing-.065f*(1-U),T);
		const float Load = FMath::SmoothStep(1.09f+.11f*U,Crest-.07f+.12f*U,Time);
		const float Free = FMath::SmoothStep(Release+.21f*U+.06f*Pair,Duration-.05f*(1-U),Time);
		FVector Hook = Hooks[Pair][j];
		Hook.Z = FMath::Lerp(-410.+U*244.,Hook.Z,double(Out));
		Hook.Z += 31.*Asymmetry*U*Out;
		Hook.X += Asymmetry*44.*U;
		Hook.Y += (1-Out)*67. + 49.*U*FMath::Sin(Plant*UE_PI);
		FVector Foot = Feet[Pair][j];
		// A bow travels back along the shaft as the tip slaps down. The
		// proximal end straightens with the shoulder while the tip grips.
		const float Proximal = FMath::Square(FMath::Max(0.f,1.f-j*.255f));
		Foot.Z -= (1-Load) * (406.*Proximal + 27.*(1-U));
		Foot.Z += (66.*Beat(Time,1.21f,1.60f,Land)-39.*Beat(Time,1.60f,Land,2.17f)) * (1.-U);
		const float Bow = FMath::Sin(U*UE_PI);
		Foot.Y += Bow*(44.*(1-Load) + 29.*Asymmetry);
		Foot.X -= 27.*Asymmetry*Bow;
		Foot.Z += 36.*Asymmetry*Bow + 18.*Bow*FMath::Sin(20.*T-U*6.);
		const FVector P = ToNest(FMath::Lerp(Hook,Foot,Plant),Arm);
		Knots[j+1] = FMath::Lerp(P,Knots[j+1],Free);
	}
}

void FTentacleBreach::Advance(float Elapsed, UProceduralMeshComponent* Spray, FMireWake* Water)
{
	using namespace Breach;
	const float Previous = Time;
	Time = Elapsed;
	auto Crossed = [&](float At) { return Previous < At && At <= Time; };
	if (Water)
	{
		const FVector Center = Spray->GetComponentLocation();
		for (int32 i=0; i<6; ++i)
		{
			const float At = Starts[i];
			const FVector Vent = Center + ToNest(Hooks[i/2][2],i);
			if (Crossed(At)) Water->Ripple(Vent,121.f);
			if (Crossed(At+.17f)) Water->Splash(Vent,143.f);
			if (Crossed(At+Swing)) Water->Splash(Center + ToNest(Feet[i/2][4],i),i<2 ? 198.f : 153.f);
		}
		if (Crossed(.93f)) Water->Ripple(Center,317.f);
		if (Crossed(BreakSurface)) Water->Erupt(Center,689.f);
		if (Crossed(Crest)) Water->Ripple(Center,737.f);
		if (Crossed(Land)) Water->Splash(Center,422.f);
	}
	DrawSpray(Spray,Jets,0);
	DrawSpray(Spray,Curtain,1);
	Spray->SetVisibility(Spray->IsMeshSectionVisible(0) || Spray->IsMeshSectionVisible(1));
}

// A fan of curved, two-sided sheets. The upper rim travels farther than
// the torn base. Each sheet has its own launch delay and ballistic arc.
void FTentacleBreach::DrawSpray(UProceduralMeshComponent* Spray, FSheets& Batch, int32 Section)
{
	using namespace Breach;
	const bool bCurtain = Section==1;
	auto& Vertices = Batch.Vertices;
	auto& Colors = Batch.Colors;
	TArray<FVector2D> UV;
	constexpr int32 Across = 10;
	constexpr int32 Along = 9;
	constexpr int32 Stride = Across+1;
	constexpr int32 Grid = Stride*(Along+1);
	const bool bBuild = Spray->GetNumSections()<=Section;
	int32 Start = 0;
	bool bVisible = false;
	TArray<int32> Triangles;
	auto Jet = [&](const FVector& Source, float Side, float Fired, float Flight,
		float Height, float Width, float Drift, float Back, float Seed)
	{
		if (bBuild)
		{
			Vertices.AddZeroed(Grid);
			Colors.AddZeroed(Grid);
			for (int32 y=0; y<=Along; ++y)
			for (int32 x=0; x<=Across; ++x)
			{
				UV.Emplace(double(x)/Across,1.-double(y)/Along);
				if (x==Across || y==Along) continue;
				const int32 i = Start+y*Stride+x;
				Triangles.Append({i,i+1,i+Stride,i+Stride,i+1,i+1+Stride});
			}
		}
		const float T = (Time-Fired)/Flight;
		if (T<=0.f || T>=1.f)
		{
			if (!bBuild) for (int32 i=Start; i<Start+Grid; ++i) Vertices[i] = FVector::ZeroVector;
			Start += Grid;
			return;
		}

		bVisible = true;
		const float Launch = FMath::SmoothStep(0.f,.23f,T);
		const float Air = 4*T*(1-T);
		const float Fade = FMath::SmoothStep(0.f,.105f,T)*(1-FMath::SmoothStep(.41f,.98f,T));
		const FVector Travel(Back,Side*Drift,0);
		for (int32 y=0; y<=Along; ++y)
		{
			const float U = float(y)/Along;
			const float Tilt = FMath::Sin(Seed+U*4+T*4)*.069f;
			const float Vertical = bCurtain ? Height*U*Air :
				Height*FMath::Max(0.f,U*Air - .84f*T*T*(1-U));
			const FVector Axis = Source + Travel*(T*(.49f+.72f*U)+.19f*U*U*Air);
			const float Alpha = Fade*FMath::SmoothStep(.03f,.30f,U)*(.75f+.25f*U);
			const auto Color = FColor(119+117*U,192+61*U,219+36*U,FMath::RoundToInt(255*Alpha));
			for (int32 x=0; x<=Across; ++x)
			{
				const int32 i = Start+y*Stride+x;
				const float V = float(x)/Across-(bCurtain ? .5f : .324f);
				const float Spread = Width*Launch*(.58f+.61f*U+.32f*T);
				const float Fold = (bCurtain ? .53f : -.47f)*V*V + Tilt*(.75f+V);
				Vertices[i] = Axis + FVector(Spread*Fold,Side*Spread*(V+Tilt*U),Vertical*(1+V*Tilt*2)+2);
				Colors[i] = Color;
			}
		}
		Start += Grid;
	};
	if (!bCurtain)
	{
		for (int32 i=0; i<6; ++i)
		{
			const float Side = i%2 ? -1.f : 1.f;
			const FVector Tip = ToNest(Feet[i/2][4],i);
			const FVector Vent = ToNest(Hooks[i/2][2],i);
			Jet(FVector(Vent.X,Vent.Y,0),Side,Starts[i]+.14f,.42f,156,146,86,29,i);
			Jet(FVector(Tip.X,Tip.Y,0),Side,Starts[i]+Swing-.04f,.55f,209-i*13,183,123,65,i+2);
		}
		// Follow the leading arm with tall arcs, then the other side with
		// a lower, wider fan. Keep the face and the escape lane clear.
		Jet({103,145,0},1,BreakSurface-.035f,.76f,514,302,118,186,2);
		Jet({29,178,0},1,BreakSurface+.026f,.86f,654,347,325,95,4);
		Jet({-34,211,0},1,BreakSurface+.11f,.66f,347,342,569,109,6);
		Jet({-181,114,0},1,BreakSurface+.07f,.63f,243,235,274,-63,1);
		Jet({67,-166,0},-1,BreakSurface-.02f,.82f,748,324,278,128,3);
		Jet({-84,-191,0},-1,BreakSurface+.062f,.75f,477,427,395,109,8);
		Jet({-166,-163,0},-1,BreakSurface+.01f,.64f,294,299,314,-147,5);
	}
	else
	{
		// A second, denser wall of water wraps around the belly while it
		// clears the pool. Its lower edge sinks back into the foamy wake.
		Jet({46,-184,0},-1,BreakSurface-.05f,.88f,638,478,178,166,7);
		Jet({74,144,0},1,BreakSurface-.022f,.83f,526,516,253,212,2);
		Jet({-174,165,0},1,BreakSurface+.048f,.66f,363,410,196,-76,3);
		Jet({-121,-139,0},-1,BreakSurface+.082f,.74f,424,399,231,-66,5);
		Jet({-192,0,0},1,BreakSurface-.03f,.62f,251,548,26,-102,9);
		Jet({-121,-32,0},-1,BreakSurface+.09f,.51f,220,383,68,-70,2);
		Jet({-190,127,0},1,Land-.031f,.57f,229,319,199,-69,4);
		Jet({-173,-69,0},-1,Land-.06f,.51f,173,374,213,-117,6);
	}
	if (bBuild) Spray->CreateMeshSection(Section,Vertices,Triangles,{},UV,Colors,{},false);
	else if (bVisible) Spray->UpdateMeshSection(Section,Vertices,{}, {},Colors,{});
	Spray->SetMeshSectionVisible(Section,bVisible);
}
