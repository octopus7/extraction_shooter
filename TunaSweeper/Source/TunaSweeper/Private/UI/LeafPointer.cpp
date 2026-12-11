#include "UI/LeafPointer.h"

#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

TSharedPtr<FLeafPointer> FLeafPointer::Apply(UGameViewportClient* Client)
{
	if (!Client) return nullptr;
	auto* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Cursors/T_LeafPointer.T_LeafPointer"));
	if (!Texture) return nullptr;

	constexpr float Scale = .4f;
	const FVector2D Size(Texture->GetSizeX() * Scale, Texture->GetSizeY() * Scale);
	const FVector2D Tip = FVector2D(9.5, 5.5) * Scale;
	auto Brush = FDeferredCleanupSlateBrush::CreateBrush(Texture, Size);
	auto Handle = MakeShared<FLeafPointer>();
	// Slate centers a software cursor on the pointer. Pad the image so its leaf tip is at that center.
	Handle->Image = SNew(SBox)
		.Padding(FMargin(Size.X - 2 * Tip.X, Size.Y - 2 * Tip.Y, 0, 0))
		.Visibility(EVisibility::HitTestInvisible)
		[SNew(SImage).Image_Lambda([Brush]() { return Brush->GetSlateBrush(); })];
	Handle->Viewport = Client;
	Handle->bPreviouslyEnabled = Client->GetIsUsingSoftwareCursorWidgets();
	for (const auto Shape : { EMouseCursor::Default, EMouseCursor::Hand, EMouseCursor::Crosshairs })
	{
		Handle->Previous.Add(Shape, Client->GetSoftwareCursorWidget(Shape));
		Client->SetSoftwareCursorWidget(Shape, Handle->Image);
	}
	Client->SetUseSoftwareCursorWidgets(true);
	return Handle;
}

FLeafPointer::~FLeafPointer()
{
	if (auto* Client = Viewport.Get())
	{
		for (const auto& Entry : Previous)
		{
			if (Client->GetSoftwareCursorWidget(Entry.Key) == Image)
				Client->SetSoftwareCursorWidget(Entry.Key, Entry.Value);
		}
		if (!bPreviouslyEnabled) Client->SetUseSoftwareCursorWidgets(false);
	}
}
