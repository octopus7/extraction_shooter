#pragma once

#include "CoreMinimal.h"
#include "Input/CursorReply.h"

class SWidget;
class UGameViewportClient;

// Keep the returned handle for as long as the screen wants the leaf pointer.
class TUNASWEEPER_API FLeafPointer
{
public:
	static TSharedPtr<FLeafPointer> Apply(UGameViewportClient* Viewport);
	~FLeafPointer();

private:
	TWeakObjectPtr<UGameViewportClient> Viewport;
	TSharedPtr<SWidget> Image;
	TMap<EMouseCursor::Type, TSharedPtr<SWidget>> Previous;
	bool bPreviouslyEnabled = true;
};
