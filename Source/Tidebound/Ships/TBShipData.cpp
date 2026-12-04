#include "Ships/TBShipData.h"
#include "Weapons/TBCannonball.h"

namespace TBShipDataCurves
{
	void SetKeys(FRuntimeFloatCurve& Curve, std::initializer_list<TPair<float, float>> Keys)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		if (!Rich)
		{
			return;
		}
		Rich->Reset();
		for (const TPair<float, float>& Key : Keys)
		{
			const FKeyHandle Handle = Rich->AddKey(Key.Key, Key.Value);
			Rich->SetKeyInterpMode(Handle, RCIM_Linear);
		}
	}

	// Fore-and-aft rig (sloop, schooner). Retuned at Checkpoint 1 from the spec 2.2 starting keys
	// (0 to 40 deg, 0.4 at 50): a fore-and-aft sail points higher, so it draws from 35 deg and is
	// strong by 60 deg; slightly weaker dead downwind, where the mainsail blankets.
	void SetForeAftKeys(FRuntimeFloatCurve& Curve)
	{
		SetKeys(Curve, { {0.f, 0.f}, {30.f, 0.f}, {35.f, 0.3f}, {45.f, 0.6f}, {60.f, 0.85f}, {90.f, 1.f}, {120.f, 0.95f}, {150.f, 0.75f}, {180.f, 0.6f} });
	}
}

UTBShipData::UTBShipData()
{
	// Fore-and-aft rig (retuned, see SetForeAftKeys) and spec section 2.4 turn-by-speed keys.
	TBShipDataCurves::SetForeAftKeys(SailEfficiencyCurve);
	TBShipDataCurves::SetKeys(TurnBySpeedCurve, { {0.f, 0.1f}, {0.5f, 1.f}, {1.f, 0.8f} });
	CannonballClass = ATBCannonball::StaticClass();
}

void UTBShipData::ResetSailCurveToForeAft()
{
	Modify();
	SailEfficiencyCurve.ExternalCurve = nullptr;
	TBShipDataCurves::SetForeAftKeys(SailEfficiencyCurve);
}

void UTBShipData::ResetSailCurveToSquare()
{
	Modify();
	SailEfficiencyCurve.ExternalCurve = nullptr;
	TBShipDataCurves::SetKeys(SailEfficiencyCurve, { {0.f, 0.f}, {60.f, 0.f}, {70.f, 0.3f}, {110.f, 0.9f}, {160.f, 1.f}, {180.f, 1.f} });
}

float UTBShipData::GetSailEfficiency(float WindAngleDeg) const
{
	const FRichCurve* Rich = SailEfficiencyCurve.GetRichCurveConst();
	return Rich ? FMath::Clamp(Rich->Eval(WindAngleDeg, 0.f), 0.f, 1.f) : 0.f;
}

float UTBShipData::GetTurnBySpeed(float SpeedFraction) const
{
	const FRichCurve* Rich = TurnBySpeedCurve.GetRichCurveConst();
	return Rich ? FMath::Max(0.f, Rich->Eval(SpeedFraction, 1.f)) : 1.f;
}
