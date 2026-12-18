#include "Interaction/LiftLaunchShot.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace LiftLaunch
{
    // Batch the stationary ribs, conduits and running lights into two draw sections per set.
    struct FPanels
    {
        TArray<FVector> Points, Normals;
        TArray<int32> Indices;
        TArray<FLinearColor> Tints;

        void Face(FVector A, FVector B, FVector C, FVector D, FColor Tint)
        {
            const int32 Start = Points.Num();
            const FVector N = FVector::CrossProduct(B-A, C-A).GetSafeNormal();
            Points.Append({A, B, C, D});
            Indices.Append({Start, Start+2, Start+1, Start, Start+3, Start+2});
            const auto Color = FLinearColor::FromSRGBColor(Tint);
            for (int32 I = 0; I < 4; ++I)
            {
                Normals.Add(N);
                Tints.Add(Color);
            }
        }

        void Block(FVector Center, FVector Size, FColor Tint, double Yaw = 0)
        {
            const FVector X = FRotator(0,Yaw,0).Vector() * (.5*Size.X);
            const FVector Y = FRotator(0,Yaw+90,0).Vector() * (.5*Size.Y);
            const FVector Z(0,0,.5*Size.Z);
            auto Pair = [&](FVector U, FVector V, FVector W)
            {
                const FVector Top = Center+W, Bottom = Center-W;
                Face(Top-U-V, Top+U-V, Top+U+V, Top-U+V, Tint);
                Face(Bottom-U-V, Bottom-U+V, Bottom+U+V, Bottom+U-V, Tint);
            };
            Pair(X,Y,Z);
            Pair(Y,Z,X);
            Pair(Z,X,Y);
        }

        // Revolve a profile. Reverse the profile for the inside of a tube.
        void Band(double R0, double Z0, double R1, double Z1, FColor Tint, bool bCutaway = false)
        {
            constexpr int32 Sides = 48;
            auto Point = [](double R, double Z, double A) { return FVector(R*FMath::Cos(A), R*FMath::Sin(A), Z); };
            for (int32 I = bCutaway ? Sides/4 : 0; I < (bCutaway ? 3*Sides/4 : Sides); ++I)
            {
                const double A = I*UE_DOUBLE_TWO_PI/Sides, B = (I+1)*UE_DOUBLE_TWO_PI/Sides;
                Face(Point(R0,Z0,A), Point(R0,Z0,B), Point(R1,Z1,B), Point(R1,Z1,A), Tint);
            }
        }

        void Bake(UProceduralMeshComponent* Mesh, int32 Index, UMaterialInterface* Surface)
        {
            Mesh->CreateMeshSection_LinearColor(Index, Points, Indices, Normals, {}, Tints, {}, false);
            Mesh->SetMaterial(Index, Surface);
        }
    };
}

void ALiftLaunchShot::BuildMechanism()
{
    using namespace LiftLaunch;
    const FColor Black(10,15,22), Gunmetal(39,53,66), RimSteel(92,112,119), Bronze(192,116,47);
    const FColor Blue(59,176,229), Amber(227,122,26), Ivory(238,226,181);
    FPanels Wall, Strips;
    // Open the camera-facing half of the shaft. Carry the ribs past the screen edges
    // at the gameplay viewing distance, with a dark service bay on either side.
    Shaft->SetRelativeLocation(FVector(0,0,ShaftBase));
    const double Radius = FMath::Clamp(ViewWidth*.245f, 260.f, 470.f);
    constexpr double CenterZ = 1440., Span = 6200.;
    const FColor Bay(5,9,14), Charcoal(17,26,34), Edge(52,69,77);
    Wall.Block({-Radius-118.,0,CenterZ},{32,9000,Span},Bay);
    Wall.Band(Radius,CenterZ+Span*.5,Radius,CenterZ-Span*.5,Black,true);
    for (int32 Sign : {-1,1})
    {
        const double Y = Sign * Radius;
        Wall.Block({-30,Y,CenterZ},{130,42,Span},Gunmetal);
        Wall.Block({37,Y,CenterZ},{9,46,Span},Charcoal);
        Wall.Block({43,Y-Sign*18.,CenterZ},{4,7,Span},RimSteel);
        Strips.Block({44,Y+Sign*4.,CenterZ},{2,3,Span},FColor(30,57,65));
        Wall.Block({-112,Y+Sign*106.,CenterZ},{144,177,Span},Charcoal);
        for (int32 K=0; K<3; ++K)
        {
            const double PipeY = Y+Sign*(59.+K*36.);
            Wall.Block({-27,PipeY,CenterZ},{30,24,Span},Gunmetal);
            Wall.Block({-10,PipeY-Sign*8.,CenterZ},{6,5,Span},Edge);
        }
        Wall.Block({-66,Y+Sign*209.,CenterZ},{156,51,Span},Gunmetal);
        Wall.Block({15,Y+Sign*209.,CenterZ},{6,34,Span},Black);
        for (int32 J=-5; J<18; ++J)
        {
            const double H = 440.+J*185.;
            Wall.Block({-66,Y+Sign*385.,H},{95,313,39},Charcoal);
            Wall.Block({-13,Y+Sign*333.,H+12.},{9,216,6},Gunmetal);
            Wall.Block({0,Y+Sign*106.,H},{40,169,34},Gunmetal);
            Wall.Block({25,Y+Sign*106.,H},{12,141,15},Black);
            Wall.Block({40,Y,H},{26,58,50},RimSteel);
            Wall.Block({55,Y,H},{7,45,36},Black);
            Strips.Block({60,Y,H},{4,25,6},J>=10 ? Amber : Blue);
            for (int32 K : {-1,1})
                Wall.Block({60,Y+Sign*17.,H+K*11.},{4,6,6},Edge);
            if (J%2==0)
                Strips.Block({24,Y+Sign*209.,H+63.},{7,9,64},FColor(77,57,29));
        }
    }
    for (int32 I=5; I<12; ++I)
    {
        const double Angle = 22.5*I;
        const FVector Out = FRotator(0,Angle,0).Vector();
        Wall.Block(Out*(Radius-9) + FVector(0,0,CenterZ), {12,8,Span}, Gunmetal, Angle);
        Wall.Block(Out*(Radius-16) + FVector(0,0,CenterZ), {4,3,Span}, RimSteel, Angle);
        // Narrow guide channels on the solid faces keep the shaft legible between the light bars.
        if (I%2 == 0)
        {
            const FVector Across = FRotator(0,Angle+90,0).Vector();
            for (int32 Sign : {-1,1})
            {
                const FVector ChannelCenter = Out*(Radius-14) + Across*(Sign*24.) + FVector(0,0,CenterZ);
                Wall.Block(ChannelCenter,{13,9,Span},Gunmetal,Angle);
                Strips.Block(ChannelCenter-Out*7,{2,3,Span},FColor(27,39,49),Angle);
            }
            for (int32 J=-5; J<18; ++J)
            {
                const FVector Clamp = Out*(Radius-18)+FVector(0,0,390+J*185);
                Wall.Block(Clamp,{12,65,23},RimSteel,Angle);
                for (int32 Sign : {-1,1})
                    Strips.Block(Clamp-Out*7+Across*(Sign*24.),{3,7,6},FColor(50,66,76),Angle);
            }
            continue;
        }
        for (int32 J=-5; J<18; ++J)
        {
            const FVector Center = Out*(Radius-12) + FVector(0,0,352+J*185);
            Wall.Block(Center, {14,21,116}, Gunmetal, Angle);
            Wall.Block(Center-Out*8, {5,16,110}, Black, Angle);
            Strips.Block(Center-Out*11, {2,8,86}, J>=10 ? Amber : Blue, Angle);
        }
    }
    for (int32 J=-5; J<18; ++J)
    {
        const double Z = 440 + J*185;
        Wall.Band(Radius,Z+13,Radius-30,Z+7,Gunmetal,true);
        Strips.Band(Radius-30,Z+7,Radius-30,Z-7,FColor(22,31,42),true);
        Wall.Band(Radius-30,Z-7,Radius,Z-13,RimSteel,true);
        Strips.Band(Radius-31,Z+2,Radius-31,Z-2, J%3==1 ? Amber : FColor(27,61,79),true);
        for (int32 Side : {-1,1})
        {
            Wall.Block({-39,Side*83.,Z}, {13,23,44}, Gunmetal);
            Strips.Block({-31,Side*83.,Z-10}, {3,15,2}, FColor(75,61,37));
            Strips.Block({-31,Side*83.,Z}, {3,15,7}, Amber);
        }
    }
    for (int32 Side : {-1,1})
    {
        Wall.Block({-42,Side*83.,CenterZ}, {6,14,Span}, RimSteel);
        Strips.Block({-38,Side*83.,CenterZ}, {1,3,Span}, FColor(39,60,70));
        Wall.Block({-43,Side*59.,CenterZ}, {6,8,Span}, Bronze);
        Wall.Block({-34,Side*9.,CenterZ}, {11,7,Span}, RimSteel);
        Wall.Block({-28,Side*9.,CenterZ}, {2,3,Span}, Bronze);
        for (int32 J=0; J<3; ++J)
            Strips.Block({-31,Side*62.,2260.+J*15}, {7,21,5}, Amber);
    }
    Wall.Bake(Shaft,0,Metal);
    Strips.Bake(Shaft,1,Lamps);

    // The recessed bore and raised lip are visible from the exterior camera.
    FPanels Casing, Ports;
    const FColor Enamel(32,82,93), Gold(245,174,54);
    Casing.Band(131,-2100,131,-98,Enamel);
    for (int32 J=0; J<5; ++J)
    {
        const double H = -338.-J*312.;
        Casing.Band(132,H-28,156,H-17,Gunmetal);
        Casing.Band(156,H-17,156,H+16,RimSteel);
        Casing.Band(156,H+16,132,H+26,Gunmetal);
        Casing.Band(157,H-6,157,H+6,Bronze);
    }
    Casing.Band(132,-148,132,-128,Ivory);
    Casing.Band(136,-116,136,-87,Black);
    Casing.Band(136,-87,153,-80,Bronze);
    Casing.Band(153,-80,153,-68,Gold);
    Casing.Band(153,-68,150,-64,Ivory);
    Casing.Band(150,-64,150,-19,Enamel);
    Casing.Band(150,-19,157,-14,Bronze);
    Casing.Band(157,-14,157,-4,Gold);
    Casing.Band(157,-4,151,0,Ivory);
    Casing.Band(151,0,114,0,Gunmetal);
    Casing.Band(114,0,111,-4,RimSteel);
    Casing.Band(111,-4,111,-80,Black);
    Ports.Band(110,-16,110,-23,Amber);
    Casing.Band(111,-80,2,-80,Black);
    for (int32 I=0; I<24; ++I)
    {
        const double Angle = I*15.;
        const FVector Out = FRotator(0,Angle,0).Vector();
        Casing.Block(Out*137+FVector(0,0,2), {9,9,5}, RimSteel, Angle);
        Casing.Block(Out*150-FVector(0,0,41), {4,23,15}, Black, Angle);
        Ports.Block(Out*153-FVector(0,0,41), {4,16,5}, Amber, Angle);
        if (I%3) continue;
        Casing.Block(Out*138-FVector(0,0,1100), {17,19,1740}, Gunmetal, Angle);
        Casing.Block(Out*148-FVector(0,0,1100), {5,8,1740}, Bronze, Angle);
        Casing.Block(Out*144-FVector(0,0,185), {38,28,180}, Gunmetal, Angle);
        Casing.Block(Out*150-FVector(0,0,103), {30,34,21}, Gold, Angle);
        Casing.Block(Out*164-FVector(0,0,180), {6,12,120}, RimSteel, Angle);
    }
    Casing.Bake(Barrel,0,Metal);
    Ports.Bake(Barrel,1,Lamps);
    FPanels Wave;
    Wave.Band(95,0,100,0,Ivory);
    Wave.Band(100,0,100,-3,Amber);
    Wave.Bake(PressureRing,0,Lamps);
}
