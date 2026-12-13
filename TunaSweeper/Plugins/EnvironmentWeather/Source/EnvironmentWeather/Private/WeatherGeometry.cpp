#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "ProceduralMeshComponent.h"

namespace
{
    // One shared vertex stream. UV.x bands select drops, rings, lightning and mist.
    struct FStormBatch
    {
        TArray<FVector> Vertices;
        TArray<FColor> Colors;
        TArray<FVector2D> UVs;
        FVector Origin;

        explicit FStormBatch(FVector InOrigin,int32 Capacity):Origin(InOrigin)
        {
            Vertices.Reserve(Capacity*4);
            UVs.Reserve(Capacity*4);
            Colors.Reserve(Capacity*4);
        }

        void Quad(FVector A,FVector B,FVector Side,int Band,float Alpha)
        {
            const FColor Color(255,255,255,FMath::RoundToInt(FMath::Clamp(Alpha,0.f,1.f)*255));
            A-=Origin;
            B-=Origin;
            Vertices.Add(A-Side); Vertices.Add(A+Side); Vertices.Add(B+Side); Vertices.Add(B-Side);
            const double U=Band*2.;
            UVs.Add({U,0}); UVs.Add({U+1,0}); UVs.Add({U+1,1}); UVs.Add({U,1});
            for (int i=0;i<4;++i) Colors.Add(Color);
        }
        void Disk(FVector P,float Radius,int Band,float Alpha)
        {
            const FVector Front(Radius,0,0);
            Quad(P-Front,P+Front,FVector(0,Radius,0),Band,Alpha);
        }
        void Draw(UProceduralMeshComponent* Mesh)
        {
            if (Vertices.IsEmpty())
            {
                if (Mesh->GetNumSections()) Mesh->ClearAllMeshSections();
                return;
            }
            // Keep a fixed index buffer within each capacity bucket.
            const int32 Padded=FMath::RoundUpToPowerOfTwo(uint32(Vertices.Num()));
            const FVector Tail=Vertices.Last();
            while(Vertices.Num()<Padded)
            {
                Vertices.Add(Tail); Colors.Add(FColor::Transparent); UVs.Add(FVector2D::ZeroVector);
            }
            const auto* Existing=Mesh->GetNumSections()?Mesh->GetProcMeshSection(0):nullptr;
            if (Existing && Existing->ProcVertexBuffer.Num()==Padded)
                Mesh->UpdateMeshSection(0,Vertices,{},UVs,Colors,{});
            else
            {
                TArray<int32> Indices;
                Indices.Reserve(Padded/4*6);
                for(int32 I=0;I<Padded;I+=4) Indices.Append({I,I+1,I+2,I,I+2,I+3});
                Mesh->CreateMeshSection(0,Vertices,Indices,{},UVs,Colors,{},false);
            }
        }
    };
}

void AWeatherRig::DrawStorm(float Seconds,const FVector& Focus)
{
    const float Rain=Blend.Current.Rain;
    const float Quality=FMath::Clamp(ParticleDensity,.1f,1.f);
    const int32 DropCount=FMath::RoundToInt(2050*Rain*Quality);
    FStormBatch Batch(Lines->GetComponentLocation(),DropCount+Hits.Num()+192);
    RainTime=FMath::Fmod(RainTime+Seconds,3600.f);
    if (DropCount)
    {
        // Use world anchored columns. Moving the camera reveals new columns without dragging rain.
        const FVector Drift(0.048,.064+.14*Blend.Current.Wind+.038*FMath::Sin(RainTime*1.7),-1);
        FRandomStream Seeds(78544);
        for(int32 I=0;I<DropCount;++I)
        {
            const double X=Seeds.FRand()*2400., Y=Seeds.FRand()*2400.;
            const float Speed=Seeds.FRandRange(1120,1720);
            const double Phase=FMath::Frac((RainTime*Speed+Seeds.FRand()*970)/970.);
            const double Travel=Phase*970.;
            FVector P(X+Drift.X*Travel,Y+Drift.Y*Travel,Focus.Z+775.-Travel);
            P.X+=2400.*FMath::RoundToDouble((Focus.X-P.X)/2400.);
            P.Y+=2400.*FMath::RoundToDouble((Focus.Y-P.Y)/2400.);
            const FVector Q=P+Drift*Seeds.FRandRange(27.f,59.f);
            const float Alpha=Seeds.FRandRange(.18f,.53f);
            const double Width=Seeds.FRandRange(.5f,1.04f);
            const double D=FVector::DistSquared(P,Eye);
            if (D<250.*250. || Weather->Blocked(P,Q)) continue;
            const FVector Side=FVector::CrossProduct(Drift,Eye-P).GetSafeNormal();
            Batch.Quad(P,Q,Side*Width,0,Alpha*FMath::Clamp(float((D-62500.)/170000.),0.f,1.f));
        }
        HitBudget=FMath::Min(64.f,HitBudget+Seconds*1100.f*Rain*Quality);
        while (HitBudget>=1)
        {
            HitBudget-=1;
            FVector P=Focus+FVector(Stream.FRandRange(-675,675),Stream.FRandRange(-940,940),0);
            bool bWater=false;
            if (!Ground(P,bWater)) continue;
            if (bWater)
            {
                // Crop near the bank. A high stone above water also clips the ring via depth testing.
                const float Radius=UWeatherSubsystem::FitRing(Stream.FRandRange(7.f,18.f),[&](FVector Offset)
                {
                    double Z;
                    return Weather->FindWater.Execute(P+Offset-FVector(0,0,1),Z) && FMath::Abs(Z-P.Z)<1.;
                });
                if (Radius>0) Hits.Add({P,0,Radius,true});
            }
            else if (Stream.FRand()<.36f) Hits.Add({P,0,float(Stream.FRandRange(2.f,5.f)),false});
        }
    }
    for(int32 i=Hits.Num()-1;i>=0;--i)
    {
        auto& H=Hits[i];
        const bool bStrike=H.Radius>50;
        const float T=(H.Life+=Seconds)/(bStrike?.83f:(H.bWater?.48f:.17f));
        if(T>=1) {Hits.RemoveAtSwap(i);continue;}
        const FVector P=H.Point+FVector(0,0,1.6);
        if(H.bWater) Batch.Disk(P,H.Radius*FMath::Sqrt(T),1,.68f*(1-T));
        if (!H.bWater || bStrike || T<.19f)
        {
            const float Size=bStrike?72.f:H.Radius*(H.bWater?.21f:1.f);
            Batch.Quad(P,P+FVector(0,0,Size*(1+T)),FVector(0,Size,0),H.bWater?4:5,.68f*(1-T));
        }
    }
    if (bLocal && Age<.38f)
    {
        for(const FArc& Arc:Bolts)
        {
            const FVector Axis=(Arc.End-Arc.Start).GetSafeNormal();
            const FVector Side=FVector::CrossProduct(Axis,Eye-Arc.Start).GetSafeNormal();
            const float A=FMath::Clamp(Flash*2.2f,0.f,1.f);
            Batch.Quad(Arc.Start-Axis*1.5,Arc.End+Axis*1.5,Side*Arc.Thickness,2,A);
            if (Arc.Thickness>2) Batch.Quad(Arc.Start,Arc.End,Side*22,3,A*.38f);
        }
        Batch.Disk(Contact+FVector(0,0,5),135,4,Flash);
    }
    Batch.Draw(Lines);
}
