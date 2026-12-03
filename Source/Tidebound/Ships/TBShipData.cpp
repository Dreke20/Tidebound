#include "Ships/TBShipData.h"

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
}

UTBShipData::UTBShipData()
{
	// Spec section 2.2 starting keys (fore-and-aft rig) and section 2.4 turn-by-speed keys.
	TBShipDataCurves::SetKeys(SailEfficiencyCurve, { {0.f, 0.f}, {40.f, 0.f}, {50.f, 0.4f}, {100.f, 1.f}, {150.f, 0.75f}, {180.f, 0.7f} });
	TBShipDataCurves::SetKeys(TurnBySpeedCurve, { {0.f, 0.1f}, {0.5f, 1.f}, {1.f, 0.8f} });
}

void UTBShipData::ResetSailCurveToForeAft()
{
	Modify();
	SailEfficiencyCurve.ExternalCurve = nullptr;
	TBShipDataCurves::SetKeys(SailEfficiencyCurve, { {0.f, 0.f}, {40.f, 0.f}, {50.f, 0.4f}, {100.f, 1.f}, {150.f, 0.75f}, {180.f, 0.7f} });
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
