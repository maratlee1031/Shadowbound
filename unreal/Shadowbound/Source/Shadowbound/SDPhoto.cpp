#include "SDPhoto.h"

#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "ImageCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TextureResource.h"
#include "Widgets/SWindow.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <wincodec.h>
#include "Microsoft/COMPointer.h"
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
	const FColor kGround(12, 12, 14);   // behind a picture that is clear in places

	// which way up a camera held it (EXIF: 1 as it is .. 8)
	int32 TurnOf(IWICBitmapFrameDecode* Frame)
	{
		TComPtr<IWICMetadataQueryReader> Notes;
		if (FAILED(Frame->GetMetadataQueryReader(&Notes)))
		{
			return 1;
		}
		int32 Turn = 1;
		for (const wchar_t* Where : {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"})
		{
			PROPVARIANT Value;
			PropVariantInit(&Value);
			if (SUCCEEDED(Notes->GetMetadataByName(Where, &Value)) && Value.vt == VT_UI2 && Value.uiVal >= 1 && Value.uiVal <= 8)
			{
				Turn = Value.uiVal;
			}
			PropVariantClear(&Value);
		}
		return Turn;
	}

	// where the pixel x, y of the picture the right way up is in the one the camera wrote (W x H)
	FIntPoint Before(int32 Turn, int32 X, int32 Y, int32 W, int32 H)
	{
		switch (Turn)
		{
		case 2: return FIntPoint(W - 1 - X, Y);
		case 3: return FIntPoint(W - 1 - X, H - 1 - Y);
		case 4: return FIntPoint(X, H - 1 - Y);
		case 5: return FIntPoint(Y, X);
		case 6: return FIntPoint(Y, H - 1 - X);
		case 7: return FIntPoint(W - 1 - Y, H - 1 - X);
		case 8: return FIntPoint(W - 1 - Y, X);
		default: return FIntPoint(X, Y);
		}
	}
}

FString FSDPhoto::Ask()
{
	FString Given;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdphoto="), Given))
	{
		return Given;
	}
	wchar_t File[2048] = {};
	wchar_t Folder[MAX_PATH] = {};
	SHGetFolderPathW(nullptr, CSIDL_MYPICTURES, nullptr, SHGFP_TYPE_CURRENT, Folder);
	OPENFILENAMEW Window = {};
	Window.lStructSize = sizeof(Window);
	const TSharedPtr<SWindow> Mine = FSlateApplication::Get().GetActiveTopLevelRegularWindow();
	Window.hwndOwner = Mine && Mine->GetNativeWindow() ? static_cast<HWND>(Mine->GetNativeWindow()->GetOSWindowHandle()) : nullptr;
	Window.lpstrFilter = L"Pictures\0*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.webp;*.heic\0";
	Window.lpstrFile = File;
	Window.nMaxFile = UE_ARRAY_COUNT(File);
	Window.lpstrInitialDir = Folder;
	Window.lpstrTitle = L"Choose a photo";
	Window.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
	::ClipCursor(nullptr);   // (the game may be holding the mouse)
	FSlateApplication::Get().ExternalModalStart();
	const bool bChosen = GetOpenFileNameW(&Window) != 0;
	FSlateApplication::Get().ExternalModalStop();
	return bChosen ? FString(File) : FString();
}

bool FSDPhoto::Read(const FString& File)
{
	Pixels.Reset();
	Extent = FIntPoint::ZeroValue;
	FPlatformMisc::CoInitialize();
	TComPtr<IWICImagingFactory> Factory;
	TComPtr<IWICBitmapDecoder> Decoder;
	TComPtr<IWICBitmapFrameDecode> Frame;
	TComPtr<IWICBitmapScaler> Small;
	TComPtr<IWICFormatConverter> Plain;
	UINT W = 0, H = 0;
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), reinterpret_cast<void**>(&Factory)))
		|| FAILED(Factory->CreateDecoderFromFilename(*File, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &Decoder))
		|| FAILED(Decoder->GetFrame(0, &Frame)) || FAILED(Frame->GetSize(&W, &H)) || W == 0 || H == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] no picture in %s"), *File);
		return false;
	}
	const double Scale = FMath::Min(1.0, double(kLongest) / FMath::Max(W, H));
	const int32 Wide = FMath::Max(1, FMath::RoundToInt(W * Scale)), High = FMath::Max(1, FMath::RoundToInt(H * Scale));
	TArray<FColor> Raw;
	Raw.SetNumUninitialized(Wide * High);
	if (FAILED(Factory->CreateBitmapScaler(&Small)) || FAILED(Small->Initialize(Frame, Wide, High, WICBitmapInterpolationModeFant))
		|| FAILED(Factory->CreateFormatConverter(&Plain))
		|| FAILED(Plain->Initialize(Small, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))
		|| FAILED(Plain->CopyPixels(nullptr, UINT(Wide * sizeof(FColor)), UINT(Raw.Num() * sizeof(FColor)), reinterpret_cast<BYTE*>(Raw.GetData()))))
	{
		return false;
	}
	const int32 Turn = TurnOf(Frame);
	Extent = Turn >= 5 ? FIntPoint(High, Wide) : FIntPoint(Wide, High);
	Pixels.SetNumUninitialized(Raw.Num());
	for (int32 y = 0; y < Extent.Y; ++y)
	{
		for (int32 x = 0; x < Extent.X; ++x)
		{
			const FIntPoint At = Before(Turn, x, y, Wide, High);
			FColor C = Raw[At.Y * Wide + At.X];
			auto Over = [&C](uint8 Top, uint8 Under) { return uint8((Top * C.A + Under * (255 - C.A) + 127) / 255); };
			C = FColor(Over(C.R, kGround.R), Over(C.G, kGround.G), Over(C.B, kGround.B), 255);
			Pixels[y * Extent.X + x] = C;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[SD] photo: %u x %u, turned %d, kept as %d x %d"), W, H, Turn, Extent.X, Extent.Y);
	return true;
}

TArray<FColor> FSDPhoto::Cut(const FVector2D& Middle, double Side) const
{
	const int32 Wide = FMath::Clamp(FMath::RoundToInt(Side), 1, FMath::Min(Extent.X, Extent.Y));
	const int32 Left = FMath::Clamp(FMath::RoundToInt(Middle.X - Wide / 2.0), 0, Extent.X - Wide);
	const int32 Top = FMath::Clamp(FMath::RoundToInt(Middle.Y - Wide / 2.0), 0, Extent.Y - Wide);
	FImage Square(Wide, Wide, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	const TArrayView64<FColor> To = Square.AsBGRA8();
	for (int32 y = 0; y < Wide; ++y)
	{
		FMemory::Memcpy(&To[int64(y) * Wide], &Pixels[(Top + y) * Extent.X + Left], Wide * sizeof(FColor));
	}
	FImage Kept;
	Square.ResizeTo(Kept, kSquare, kSquare, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	return TArray<FColor>(Kept.AsBGRA8().GetData(), kSquare * kSquare);
}

UTexture2D* FSDPhoto::Texture(const TArray<FColor>& From, const FIntPoint& Size)
{
	UTexture2D* It = From.Num() == Size.X * Size.Y && Size.X > 0 ? UTexture2D::CreateTransient(Size.X, Size.Y, PF_B8G8R8A8) : nullptr;
	if (It)
	{
		It->SRGB = true;
		It->Filter = TF_Bilinear;
		It->AddressX = It->AddressY = TA_Clamp;
		FMemory::Memcpy(It->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), From.GetData(), From.Num() * sizeof(FColor));
		It->GetPlatformData()->Mips[0].BulkData.Unlock();
		It->UpdateResource();
	}
	return It;
}
