#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Dom/JsonObject.h"
#include "JMStreamClient.generated.h"

class IWebSocket;

DECLARE_MULTICAST_DELEGATE_OneParam(FJMOnFrame, const TArray<uint8>& /*Jpeg*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FJMOnStatus, const FString& /*Text*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FJMOnState, bool /*bConnected*/, bool /*bLive*/);

/**
 * Video-edit streaming websocket client.
 * Protocol: {"type":"start",...} + {"type":"frame_meta"} + binary JPEG uplink,
 * binary JPEG downlink, JSON status messages.
 */
UCLASS()
class JOYMIRROR_API UJMStreamClient : public UObject
{
	GENERATED_BODY()

public:
	void Connect(const FString& InHost, int32 InPort, const FString& InPath = TEXT("/ws"));
	void Disconnect();
	bool IsConnected() const;
	bool IsLive() const { return bSessionLive; }
	bool IsConnecting() const { return bConnecting; }

	/** Start (or restart) a session; the server tears down the previous one. */
	void StartSession(const FString& Prompt, const FString& RefDataUrl, int32 Width, int32 Height,
	                  int32 Quality, int32 Steps, int32 MaxTemporalIds, int32 Fps);
	void SendFrame(const TArray<uint8>& Jpeg);

	FJMOnFrame OnFrame;
	FJMOnStatus OnStatus;
	FJMOnState OnState;

private:
	void HandleConnected();
	void HandleConnectionError(const FString& Error);
	void HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
	void HandleMessage(const FString& Message);
	void HandleRawMessage(const void* Data, SIZE_T Size, SIZE_T BytesRemaining);
	void SendText(const FString& Text);
	void SendPendingStart();

	TSharedPtr<IWebSocket> Socket;
	FString Host = TEXT("10.0.1.116");
	FString Path = TEXT("/ws");
	int32 Port = 8080;
	FString PendingStartJson;
	bool bConnecting = false;
	bool bSessionLive = false;
	bool bStartSent = false;
	int32 Seq = 0;
	double FrameInterval = 1.0 / 24.0;
	double LastFrameSendTime = 0.0;
	TArray<uint8> RxAccum;
};
