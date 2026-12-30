// Udaje gre: tworzy pamiec "LMU_Data" i symuluje wyscig. Do testow bez LMU. Argumenty: liczba sekund, przyspieszenie,
// "flaga" (niebieska flaga) albo "lift"/"boks" (krotki tor, malo energii / wyscig z jednym postojem).
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "../src/lmu_data.h"
static void liftRace(LMUObjectOut* d, double secs, double speed, bool stop) {
    auto& in = d->scoring.scoringInfo; auto& c = d->scoring.vehScoringInfo[0]; auto& t = d->telemetry.telemInfo[0];
    in.mLapDist = 5000; in.mEndET = stop ? 3000 : 1950; in.mNumVehicles = d->telemetry.activeVehicles = 1; d->telemetry.playerVehicleIdx = 0;
    c.mIsPlayer = true; c.mID = t.mID = 1; c.mPlace = 1; c.mEstimatedLapTime = 100; strcpy(c.mVehicleClass, "GT3"); strcpy(c.mDriverName, "Test"); strcpy(t.mVehicleName, "Auto");
    t.mFuelCapacity = 100; t.mLocalVel.z = -50;
    double used = 0, last = 0; int tick = 0;
    const DWORD t0 = GetTickCount();
    for (double et = 0; (GetTickCount() - t0) / 1000.0 < secs; Sleep(10), tick++) {
        et = (GetTickCount() - t0) / 1000.0 * speed;
        const double pr = et / 100 + 0.8, m = std::fmod((pr - (int)pr) * 5000, 1250);
        const bool brake = m > 1100;
        if (!brake) used += (et - last) * 50 / 4400;
        last = et;
        t.mUnfilteredThrottle = !brake; t.mUnfilteredBrake = brake;
        t.mVirtualEnergy = (float)(1 - used * 0.0515); t.mFuel = 62 - used * 3; t.mElapsedTime = et;
        if (tick % 16 == 0) {
            if ((int)pr > c.mTotalLaps) { c.mLastLapTime = 100; c.mLapStartET = et; }
            c.mTotalLaps = (int)pr; c.mLapDist = (pr - (int)pr) * 5000; c.mTimeIntoLap = c.mLapDist / 50;
            in.mCurrentET = et;
        }
    }
}
int main(int argc, char** argv) {
    const double secs = argc > 1 ? atof(argv[1]) : 60, speed = argc > 2 ? atof(argv[2]) : 1;
    HANDLE m = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(LMUObjectOut), "LMU_Data");
    auto* d = (LMUObjectOut*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(LMUObjectOut));
    auto& in = d->scoring.scoringInfo;
    const double cut = argc > 4 ? atof(argv[4]) : 1;  // czwarty argument: ile razy krotszy tor
    const double L = 13626 / cut; const int N = 40;
    strcpy(in.mTrackName, "Le Mans"); in.mSession = 10; in.mEndET = 6 * 3600; in.mMaxLaps = 2147483647; in.mLapDist = L;
    in.mGamePhase = 5; in.mInRealtime = true; in.mTrackTemp = 28; in.mAvgPathWetness = 0.12;
    in.mTrackLimitsStepsPerPoint = 4; in.mTrackLimitsStepsPerPenalty = 20;
    if (argc > 5) in.mSession = atoi(argv[5]);  // piaty: numer sesji (1 trening, 5 kwalifikacje, 10 wyscig)
    d->telemetry.activeVehicles = N; d->telemetry.playerVehicleIdx = 3; d->telemetry.playerHasVehicle = true;
    if (argc > 3 && (!strcmp(argv[3], "lift") || !strcmp(argv[3], "boks"))) { liftRace(d, secs, speed, argv[3][0] == 'b'); return 0; }
    const char* cls[] = {"Hyper", "LMP2_ELMS", "GT3"}; const double lt[] = {207 / cut, 217 / cut, 238 / cut};
    in.mAmbientTemp = 21; in.mTimeOfDay = 57600; in.mCloudCoverage = 3; in.mTrackGripLevel = 2;
    const auto place = [&](double pr, LMUVect3& p, LMUVect3 (&ori)[3]) {  // tor: znieksztalcona elipsa
        const auto at = [](double a, double& x, double& z) { x = (2000 + 300 * std::sin(3 * a)) * std::cos(a); z = (1300 + 250 * std::cos(2 * a)) * std::sin(a); };
        const double a = (pr - std::floor(pr)) * 6.283185; double x2, z2;
        at(a, p.x, p.z); at(a + 0.001, x2, z2);
        double fx = x2 - p.x, fz = z2 - p.z; const double l = std::sqrt(fx * fx + fz * fz); fx /= l; fz /= l;
        ori[0] = {-fz, 0, -fx}; ori[1] = {0, 1, 0}; ori[2] = {fx, 0, -fz};
    };
    static int laps[104]; static double start[104];
    const DWORD t0 = GetTickCount(); int tick = 0;
    for (double et = 0; (GetTickCount() - t0) / 1000.0 < secs; Sleep(15), tick++) {
        et = (GetTickCount() - t0) / 1000.0 * speed;
        const bool scoring = tick % 12 == 0;
        for (int i = 0; i < N; i++) {
            auto& c = d->scoring.vehScoringInfo[i]; auto& t = d->telemetry.telemInfo[(i + 3 - 20 + N) % N];
            const int k = i < 14 ? 0 : i < 19 ? 1 : 2; const double lap = lt[k] + i * 0.1 + std::sin(et / 300 + i) * 0.5;
            const double pr = et / lap + 0.9 - i * 0.006, f = pr - (int)pr; const int n = (int)pr;
            t.mID = 100 + i; t.mElapsedTime = et; strcpy(t.mVehicleName, "Auto");
            place(pr, t.mPos, t.mOri);
            if (i == 20) {
                const bool brake = std::fmod(f * 20, 1) > 0.8; const double m = std::fmod(et, 6) / 6;
                t.mUnfilteredThrottle = brake ? 0 : 1; t.mUnfilteredBrake = brake ? 0.7 : 0; t.mUnfilteredSteering = std::sin(et) * 0.4;
                t.mLocalVel.z = -(50 + 20 * m); t.mGear = 2 + (int)(m * 5); t.mEngineMaxRPM = 8500; t.mEngineRPM = 6000 + 2500 * std::fmod(m * 5, 1); t.mEngineTorque = brake ? -40 : 400;
                // Szosty argument "silnik": od 10. sekundy bez mocy, od 16. zgaszony, od 22. znowu pracuje.
                if (argc > 6 && !strcmp(argv[6], "silnik")) { const double z = (GetTickCount() - t0) / 1000.0; t.mFilteredThrottle = t.mUnfilteredThrottle; if (z > 10 && z < 16) t.mEngineTorque = -20; if (z >= 16 && z < 22) { t.mEngineRPM = 0; t.mEngineTorque = 0; } }
                t.mTC = 5; t.mTCMax = 11; t.mTCActive = std::fmod(et, 3) < 0.4; t.mABS = 4; t.mABSMax = 9; t.mABSActive = brake; t.mRearBrakeBias = 0.45;
                t.mElectricBoostMotorState = 2; t.mBatteryChargeFraction = 0.5; t.mDentSeverity[1] = 1; t.mFuelCapacity = 110;
            } else if (i == 19) {  // rywal obok gracza: 3 m w prawo, 2 m do przodu
                const auto& q = d->telemetry.telemInfo[3];
                t.mPos.x = q.mPos.x - q.mOri[0].x * 3 - q.mOri[0].z * 2; t.mPos.z = q.mPos.z - q.mOri[2].x * 3 - q.mOri[2].z * 2;
            }
            t.mFuel = 90 - std::fmod(pr * 6.1, 80); t.mVirtualEnergy = (float)(1 - std::fmod(pr * 0.071, 0.95)); t.mTrackLimitsSteps = 9;
            for (int w = 0; w < 4; w++) { auto& q = t.mWheels[w]; q.mTireCarcassTemperature = 353 + w * 3; q.mOptimalTemp = 363.15f; for (int j = 0; j < 3; j++) { q.mTemperature[j] = 340 + w * 3 + j * 5; q.mTireInnerLayerTemperature[j] = 349 + w * 3; } q.mWear = 0.93 - w * 0.05 - pr * 0.012; q.mPressure = 180; q.mBrakeTemp = 480 + 273.15; q.mOptimalTemp = 85; q.mCompoundType = 1; }
            if (!scoring) continue;
            c.mID = 100 + i; c.mIsPlayer = i == 20; c.mPlace = i + 1; c.mPos = t.mPos; c.mTimeBehindLeader = i * 4.1; c.mSector = f < 0.33 ? 1 : f < 0.66 ? 2 : 0;
            snprintf(c.mDriverName, 32, i == 21 ? "Żółć Źdźbło" : "Jan Kierowca%d", i); strcpy(c.mVehicleClass, cls[k]); sprintf(c.mVehicleName, "Zespol 2026 #%d:WEC", 10 + i);
            if (n > laps[i]) {
                const double full = et - start[i];
                if (laps[i]) { c.mLastLapTime = full; c.mLastSector1 = full * 0.33; c.mLastSector2 = full * 0.66; if (c.mBestLapTime <= 0 || full < c.mBestLapTime) c.mBestLapTime = full; }
                laps[i] = n; start[i] = c.mLapStartET = et;
            }
            if (f > 0.33) c.mCurSector1 = lap * 0.33; if (f > 0.66) c.mCurSector2 = lap * 0.66;
            c.mTotalLaps = n; c.mLapDist = f * L; c.mEstimatedLapTime = lt[k]; c.mTimeIntoLap = f * lt[k];
        }
        if (!scoring) continue;
        d->scoring.vehScoringInfo[20].mFlag = argc > 3 ? 6 : 0;  // trzeci argument: niebieska flaga
        in.mNumVehicles = N; in.mCurrentET = et;
    }
}
