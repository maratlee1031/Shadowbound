#include "SDPadPicture.h"

const FSDPadPicture& FSDPadPicture::Of(ESDPadKind Kind)
{
	// pad.png by tools/make_pad_diagram.py, the others by tools/make_pad_pictures.py
	static const FSDPadPicture Xbox = {TEXT("ui/pad.png"), FVector2D(413, 368), FVector2D(1168, 368), 102.f, FVector2D(970, 655), FVector2D(683, 366), FVector2D(897, 368)};
	static const FSDPadPicture Sony = {TEXT("ui/pad_playstation.png"), FVector2D(538, 717), FVector2D(1270, 503), 116.f, FVector2D(1031, 717), FVector2D(478, 355), FVector2D(1093, 355), FVector2D(311, 200), FVector2D(311, 60)};
	static const FSDPadPicture Switch = {TEXT("ui/pad_switch.png"), FVector2D(426, 426), FVector2D(1147, 426), 86.f, FVector2D(1147, 680), FVector2D(511, 262), FVector2D(1061, 262), FVector2D(382, 200), FVector2D(382, 60)};
	return Kind == ESDPadKind::PlayStation || Kind == ESDPadKind::Other ? Sony : Kind == ESDPadKind::Switch ? Switch : Xbox;
}

FVector2D FSDPadPicture::At(ESDPadButton Button) const
{
	switch (Button)
	{
	case ESDPadButton::South: return Face + FVector2D(0.0, FaceApart);
	case ESDPadButton::North: return Face - FVector2D(0.0, FaceApart);
	case ESDPadButton::East: return Face + FVector2D(FaceApart, 0.0);
	case ESDPadButton::West: return Face - FVector2D(FaceApart, 0.0);
	case ESDPadButton::LB: return Shoulder;
	case ESDPadButton::RB: return FVector2D(kWidth - Shoulder.X, Shoulder.Y);
	case ESDPadButton::LT: return Trigger;
	case ESDPadButton::RT: return FVector2D(kWidth - Trigger.X, Trigger.Y);
	case ESDPadButton::LS: return LeftStick;
	case ESDPadButton::RS: return RightStick;
	case ESDPadButton::View: return View;
	case ESDPadButton::Menu: return Menu;
	default: return FVector2D::ZeroVector;
	}
}
