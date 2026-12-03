#include "JMStreamClient.h"
#include "JoyMirror.h"
#include "IWebSocket.h"
#include "WebSocketsModule.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"

namespace
{
	FString JsonToString(const TSharedRef<FJsonObject>& Obj)
	{
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Obj, Writer);
		return Out;
	}
}

void UJMStreamClient::Connect(const FString& InHost, int32 InPort, const FString& InPath)
{
	Host = InHost;
	Port = InPort;
	Path = InPath.IsEmpty() ? TEXT("/ws") : InPath;
	if (!Path.StartsWith(TEXT("/")))
	{
		Path = TEXT("/") + Path;
	}

	if (Socket.IsValid())
	{
		Socket->OnConnected().Clear();
		Socket->OnConnectionError().Clear();
		Socket->OnClosed().Clear();
		Socket->OnMessage().Clear();
		Socket->OnRawMessage().Clear();
		Socket->Close(1000, TEXT("reconnect"));
		Socket.Reset();
	}

	const FString Url = FString::Printf(TEXT("ws://%s:%d%s"), *Host, Port, *Path);
	UE_LOG(LogJoyMirror, Log, TEXT("WS connect %s"), *Url);

	Socket = FWebSocketsModule::Get().CreateWebSocket(Url);
	Socket->OnConnected().AddUObject(this, &UJMStreamClient::HandleConnected);
	Socket->OnConnectionError().AddUObject(this, &UJMStreamClient::HandleConnectionError);
	Socket->OnClosed().AddUObject(this, &UJMStreamClient::HandleClosed);
	Socket->OnMessage().AddUObject(this, &UJMStreamClient::HandleMessage);
	Socket->OnRawMessage().AddUObject(this, &UJMStreamClient::HandleRawMessage);

	bConnecting = true;
	bSessionLive = false;
	bStartSent = false;
	Socket->Connect();
}

void UJMStreamClient::Disconnect()
{
	if (Socket.IsValid())
	{
		if (Socket->IsConnected())
		{
			SendText(TEXT("{\"type\":\"stop\"}"));
			Socket->Close(1000, TEXT("bye"));
		}
		Socket.Reset();
	}
	bConnecting = false;
	bSessionLive = false;
	bStartSent = false;
}

bool UJMStreamClient::IsConnected() const
{
	return Socket.IsValid() && Socket->IsConnected();
}

void UJMStreamClient::StartSession(const FString& Prompt, const FString& RefDataUrl, int32 Width, int32 Height,
                                   int32 Quality, int32 Steps, int32 MaxTemporalIds, int32 Fps)
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("type"), TEXT("start"));
	Obj->SetStringField(TEXT("session_id"), FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens));
	Obj->SetStringField(TEXT("prompt"), Prompt);
	Obj->SetNumberField(TEXT("width"), Width);
	Obj->SetNumberField(TEXT("height"), Height);
	Obj->SetNumberField(TEXT("num_inference_steps"), Steps);
	Obj->SetBoolField(TEXT("use_pe"), false);
	Obj->SetStringField(TEXT("detection_mode"), TEXT("off"));
	Obj->SetNumberField(TEXT("seed"), 42);
	Obj->SetNumberField(TEXT("kv_reset_frames"), 0);
	Obj->SetNumberField(TEXT("output_quality"), Quality);
	Obj->SetNumberField(TEXT("fps"), Fps);
	Obj->SetStringField(TEXT("output_codec"), TEXT("mjpeg"));
	Obj->SetStringField(TEXT("input_codec"), TEXT("mjpeg"));
	Obj->SetNumberField(TEXT("max_temporal_ids"), MaxTemporalIds);
	Obj->SetBoolField(TEXT("freeze_kv_on_static"), true);
	Obj->SetNumberField(TEXT("static_diff_thresh"), 0.5);
	Obj->SetBoolField(TEXT("profile_timings"), false);

	if (!RefDataUrl.IsEmpty())
	{
		Obj->SetStringField(TEXT("ref_image"), RefDataUrl);
		Obj->SetStringField(TEXT("task_type"), TEXT("rv2v"));
	}
	else
	{
		Obj->SetStringField(TEXT("task_type"), TEXT("v2v"));
	}

	PendingStartJson = JsonToString(Obj);
	bStartSent = false;
	bSessionLive = false;
	Seq = 0;
	FrameInterval = 1.0 / FMath::Max(1, Fps);
	SendPendingStart();

	UE_LOG(LogJoyMirror, Log, TEXT("session start: %s"), *Prompt.Left(80));
}

void UJMStreamClient::SendPendingStart()
{
	if (PendingStartJson.IsEmpty())
	{
		return;
	}
	if (Socket.IsValid() && Socket->IsConnected())
	{
		SendText(PendingStartJson);
		bStartSent = true;
		LastFrameSendTime = 0.0;
		OnStatus.Broadcast(TEXT("正在启动会话…"));
	}
}

void UJMStreamClient::SendFrame(const TArray<uint8>& Jpeg)
{
	if (!Socket.IsValid() || !Socket->IsConnected() || !bStartSent || Jpeg.Num() < 4)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (Now - LastFrameSendTime < FrameInterval)
	{
		return;
	}
	LastFrameSendTime = Now;

	TSharedRef<FJsonObject> Meta = MakeShared<FJsonObject>();
	Meta->SetStringField(TEXT("type"), TEXT("frame_meta"));
	Meta->SetNumberField(TEXT("seq"), Seq++);
	Meta->SetNumberField(TEXT("t_capture_ms"), Now * 1000.0);
	SendText(JsonToString(Meta));

	Socket->Send(Jpeg.GetData(), Jpeg.Num(), true);
	static int32 SendLogCounter = 0;
	if ((++SendLogCounter % 120) == 1)
	{
		UE_LOG(LogJoyMirror, Log, TEXT("uplink frame %d (%d bytes)"), SendLogCounter, Jpeg.Num());
	}
}

void UJMStreamClient::SendText(const FString& Text)
{
	if (Socket.IsValid() && Socket->IsConnected())
	{
		Socket->Send(Text);
	}
}

void UJMStreamClient::HandleConnected()
{
	bConnecting = false;
	UE_LOG(LogJoyMirror, Log, TEXT("WS connected"));
	OnState.Broadcast(true, bSessionLive);
	OnStatus.Broadcast(TEXT("已连接"));

	if (!PendingStartJson.IsEmpty())
	{
		SendPendingStart();
	}
}

void UJMStreamClient::HandleConnectionError(const FString& Error)
{
	bConnecting = false;
	bSessionLive = false;
	UE_LOG(LogJoyMirror, Warning, TEXT("WS error: %s"), *Error);
	OnState.Broadcast(false, false);
	OnStatus.Broadcast(FString::Printf(TEXT("连接失败: %s"), *Error.Left(40)));
}

void UJMStreamClient::HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
	bConnecting = false;
	bSessionLive = false;
	bStartSent = false;
	UE_LOG(LogJoyMirror, Warning, TEXT("WS closed %d %s"), StatusCode, *Reason);
	OnState.Broadcast(false, false);
	OnStatus.Broadcast(TEXT("连接已断开"));
}

void UJMStreamClient::HandleMessage(const FString& Message)
{
	TSharedPtr<FJsonObject> Obj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Message);
	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		return;
	}

	const FString Type = Obj->GetStringField(TEXT("type"));
	UE_LOG(LogJoyMirror, Log, TEXT("WS msg: %s"), *Type);
	if (Type == TEXT("started"))
	{
		bSessionLive = true;
		OnState.Broadcast(true, true);
		OnStatus.Broadcast(TEXT("模型已就绪"));
		const bool bHasRef = Obj->HasField(TEXT("ref_image")) && Obj->GetBoolField(TEXT("ref_image"));
		UE_LOG(LogJoyMirror, Log, TEXT("session started ref=%d"), bHasRef ? 1 : 0);
	}
	else if (Type == TEXT("session_granted"))
	{
		if (!bStartSent)
		{
			SendPendingStart();
		}
		OnStatus.Broadcast(TEXT("会话已分配"));
	}
	else if (Type == TEXT("queue_position"))
	{
		const int32 Ahead = Obj->HasField(TEXT("ahead")) ? (int32)Obj->GetNumberField(TEXT("ahead"))
		                                                 : (int32)Obj->GetNumberField(TEXT("position"));
		OnStatus.Broadcast(FString::Printf(TEXT("排队中 · 前方 %d"), FMath::Max(0, Ahead)));
	}
	else if (Type == TEXT("session_timeout"))
	{
		bSessionLive = false;
		bStartSent = false;
		OnState.Broadcast(IsConnected(), false);
		OnStatus.Broadcast(TEXT("会话空闲超时，正在重连…"));
		Disconnect();
	}
	else if (Type == TEXT("waiting_face"))
	{
		OnStatus.Broadcast(TEXT("等待人脸入镜…"));
	}
	else if (Type == TEXT("waiting_person") || Type == TEXT("waiting_full_body"))
	{
		OnStatus.Broadcast(TEXT("请让上半身入镜…"));
	}
	else if (Type == TEXT("error"))
	{
		const FString Msg = Obj->GetStringField(TEXT("message"));
		OnStatus.Broadcast(FString::Printf(TEXT("服务端错误: %s"), *Msg.Left(48)));
		UE_LOG(LogJoyMirror, Warning, TEXT("server error: %s"), *Msg);
	}
	else if (Type == TEXT("stopped"))
	{
		bSessionLive = false;
		bStartSent = false;
	}
}

void UJMStreamClient::HandleRawMessage(const void* Data, SIZE_T Size, SIZE_T BytesRemaining)
{
	RxAccum.Append(static_cast<const uint8*>(Data), (int32)Size);
	if (BytesRemaining == 0)
	{
		if (RxAccum.Num() > 4 && RxAccum[0] == 0xFF && RxAccum[1] == 0xD8)
		{
			OnFrame.Broadcast(RxAccum);
		}
		RxAccum.Reset();
	}
}
