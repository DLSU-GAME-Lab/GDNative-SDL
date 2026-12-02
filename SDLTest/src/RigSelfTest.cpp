// ---------------------------------------------------------------------------
// Responsibilities: check the rig math against hand-worked numbers. Runs in a few
// microseconds, once at startup, and touches no renderer.
// ---------------------------------------------------------------------------

#include "RigSelfTest.h"
#include "RigData.h"
#include "RigPose.h"
#include "RigSerializer.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstring>

namespace
{
    int nChecks = 0;
    int nFailed = 0;

    void check(bool bCondition, const char* strWhat)
    {
        nChecks++;
        if (!bCondition)
        {
            nFailed++;
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigSelfTest] FAILED: %s", strWhat);
        }
    }

    bool near(float fA, float fB, float fTolerance = 0.001f)
    {
        return std::fabs(fA - fB) <= fTolerance;
    }

    // angles are equal when they differ by a multiple of 360
    bool nearAngle(float fA, float fB, float fTolerance = 0.01f)
    {
        float fDelta = std::fmod(fA - fB, 360.0f);
        if (fDelta > 180.0f) fDelta -= 360.0f;
        if (fDelta < -180.0f) fDelta += 360.0f;
        return std::fabs(fDelta) <= fTolerance;
    }

    // root at (100, 50), arm 10 along x turned 90 degrees (up on screen), hand 20 along the arm
    void buildArm(RigData& data)
    {
        const int nRoot = data.addBone("root", -1);
        data.vecBone[nRoot].pos = Vector2D(100.0f, 50.0f);

        const int nArm = data.addBone("arm", nRoot);
        data.vecBone[nArm].pos = Vector2D(10.0f, 0.0f);
        data.vecBone[nArm].fRotation = 90.0f;

        const int nHand = data.addBone("hand", nArm);
        data.vecBone[nHand].pos = Vector2D(20.0f, 0.0f);
    }
}

bool RigSelfTest::run()
{
    nChecks = 0;
    nFailed = 0;

    // ---- easing ----
    check(near(RigData::ease(RigCurve::QUAD_IN, 0.5f), 0.25f), "quadIn(0.5) = 0.25");
    check(near(RigData::ease(RigCurve::CUBIC_OUT, 0.5f), 0.875f), "cubicOut(0.5) = 0.875");
    check(near(RigData::ease(RigCurve::QUAD_IN_OUT, 0.5f), 0.5f), "quadInOut(0.5) = 0.5");
    check(near(RigData::ease(RigCurve::SMOOTH, 0.25f), 0.15625f) && near(RigData::ease(RigCurve::SMOOTH, 0.5f), 0.5f), "smooth(0.25) = 0.15625, smooth(0.5) = 0.5");
    {
        RigCurve ECurve = RigCurve::LINEAR;
        check(RigData::findCurve("smooth", ECurve) && ECurve == RigCurve::SMOOTH, "the curve name 'smooth' is known");
    }
    for (int i = 0; i < (int)RigCurve::COUNT; i++)
    {
        const RigCurve ECurve = (RigCurve)i;
        check(near(RigData::ease(ECurve, 0.0f), 0.0f), "every curve starts at 0");
        check(near(RigData::ease(ECurve, 1.0f), 1.0f), "every curve ends at 1");
    }

    // ---- track sampling ----
    {
        RigTrack track;
        float fX = 0.0f;
        float fY = 0.0f;
        check(!track.sample(0.0f, fX, fY), "an empty track has no value");

        track.setKey(1.0f, 10.0f, 0.0f, RigCurve::LINEAR);
        track.setKey(0.0f, 0.0f, 0.0f, RigCurve::STEPPED);   // inserted before the first one
        check(track.vecKey.size() == 2 && track.vecKey[0].fTime == 0.0f, "keys stay sorted by time");

        track.sample(0.9f, fX, fY);
        check(near(fX, 0.0f), "stepped holds the first value");
        track.sample(-5.0f, fX, fY);
        check(near(fX, 0.0f), "before the first key the first value is held");
        track.sample(5.0f, fX, fY);
        check(near(fX, 10.0f), "after the last key the last value is held");

        track.setKey(1.0f, 20.0f, 0.0f, RigCurve::LINEAR);   // same time: replaced
        check(track.vecKey.size() == 2 && near(track.vecKey[1].fValue[0], 20.0f), "a key at the same time is replaced");
        track.removeKey(0);
        check(track.vecKey.size() == 1, "removeKey removes one key");
    }

    // ---- bone hierarchy ----
    {
        RigData data;
        buildArm(data);
        RigPose pose(&data);

        const Vector2D hand = pose.getWorldPosition(2);
        check(near(hand.x, 110.0f) && near(hand.y, 30.0f), "hand is 20 up from the arm (110, 30)");
        check(nearAngle(pose.getWorld(1).getRotation(), 90.0f), "arm world rotation is 90");

        // a parent's scale scales the offsets of its children
        pose.getLocal(0).scale = Vector2D(2.0f, 2.0f);
        pose.updateWorld();
        const Vector2D scaled = pose.getWorldPosition(2);
        check(near(scaled.x, 120.0f) && near(scaled.y, 10.0f), "root scale 2 -> hand at (120, 10)");

        // the owner's transform moves everything
        pose.setToSetup();
        pose.setRootMatrix(RigMatrix::fromTRS(Vector2D(5.0f, 5.0f), 0.0f, Vector2D(1.0f, 1.0f)));
        pose.updateWorld();
        const Vector2D moved = pose.getWorldPosition(2);
        check(near(moved.x, 115.0f) && near(moved.y, 35.0f), "root matrix (5, 5) moves the hand");

        // inverse
        const RigMatrix m = RigMatrix::fromTRS(Vector2D(3.0f, 4.0f), 30.0f, Vector2D(2.0f, 0.5f));
        const Vector2D back = m.inverse().transformPoint(m.transformPoint(Vector2D(7.0f, -2.0f)));
        check(near(back.x, 7.0f) && near(back.y, -2.0f), "inverse undoes the transform");

        pose.setToSetup();
        pose.setRootMatrix(RigMatrix());
        pose.updateWorld();
        const Vector2D tip = pose.getWorldTip(2);
        check(near(tip.x, 110.0f) && near(tip.y, -10.0f), "hand tip is 40 further up (110, -10)");
    }

    // ---- animation ----
    {
        RigData data;
        buildArm(data);

        RigAnimationData swing;
        swing.strName = "swing";
        swing.fDuration = 1.0f;
        swing.getTrack(1, RigChannel::ROTATE).setKey(0.0f, 0.0f, 0.0f, RigCurve::LINEAR);
        swing.getTrack(1, RigChannel::ROTATE).setKey(1.0f, 90.0f, 0.0f, RigCurve::LINEAR);
        swing.getTrack(2, RigChannel::TRANSLATE).setKey(0.0f, 0.0f, 0.0f, RigCurve::QUAD_IN);
        swing.getTrack(2, RigChannel::TRANSLATE).setKey(1.0f, 10.0f, 0.0f, RigCurve::LINEAR);

        RigPose pose(&data);
        pose.setToSetup();
        pose.applyAnimation(swing, 0.5f);
        check(near(pose.getLocal(1).fRotation, 135.0f), "arm rotation = setup 90 + 45 at t = 0.5");
        check(near(pose.getLocal(2).pos.x, 22.5f), "hand x = 20 + 10 * quadIn(0.5) = 22.5");
        check(near(pose.getLocal(0).pos.x, 100.0f), "a bone without a track keeps its setup");

        // mixing
        RigAnimationData a;
        a.getTrack(1, RigChannel::ROTATE).setKey(0.0f, 170.0f, 0.0f, RigCurve::LINEAR);
        RigAnimationData b;
        b.getTrack(1, RigChannel::ROTATE).setKey(0.0f, -170.0f, 0.0f, RigCurve::LINEAR);

        pose.setToSetup();
        pose.applyAnimation(a, 0.0f, 1.0f);
        pose.applyAnimation(b, 0.0f, 0.5f);
        check(nearAngle(pose.getLocal(1).fRotation, 270.0f), "mixing goes the short way round (260 and -80 meet at 270)");

        pose.setToSetup();
        pose.applyAnimation(a, 0.0f, 1.0f);
        pose.applyAnimation(b, 0.0f, 1.0f);
        check(near(pose.getLocal(1).fRotation, -80.0f), "weight 1 takes the value as it is");

        pose.setToSetup();
        pose.applyAnimation(swing, 0.5f);
        pose.getLocal(1).fRotation += 10.0f;   // procedural change on top of the animation
        pose.updateWorld();
        check(near(pose.getLocal(1).fRotation, 145.0f), "procedural change on top of an animation");
    }

    // ---- lookAt ----
    {
        RigData data;
        data.addBone("b", -1);
        RigPose pose(&data);

        pose.lookAt(0, Vector2D(0.0f, -10.0f));
        check(nearAngle(pose.getLocal(0).fRotation, 90.0f), "lookAt a point above -> 90");
        pose.lookAt(0, Vector2D(10.0f, 0.0f));
        check(nearAngle(pose.getLocal(0).fRotation, 0.0f), "lookAt a point to the right -> 0");
        pose.lookAt(0, Vector2D(-10.0f, 0.0f));
        check(nearAngle(pose.getLocal(0).fRotation, 180.0f), "lookAt a point to the left -> 180");
        pose.lookAt(0, Vector2D(0.0f, 10.0f));
        check(nearAngle(pose.getLocal(0).fRotation, -90.0f), "lookAt a point below -> -90");

        pose.setToSetup();
        pose.setRootMatrix(RigMatrix::fromTRS(Vector2D(5.0f, 5.0f), 0.0f, Vector2D(1.0f, 1.0f)));
        pose.lookAt(0, Vector2D(5.0f, -5.0f));
        check(nearAngle(pose.getLocal(0).fRotation, 90.0f), "lookAt follows the root matrix");

        pose.setToSetup();
        pose.setRootMatrix(RigMatrix());
        pose.lookAt(0, Vector2D(0.0f, -10.0f), 0.5f);
        check(nearAngle(pose.getLocal(0).fRotation, 45.0f), "lookAt at weight 0.5 -> halfway");

        // the tip of a bone that was aimed
        pose.setToSetup();
        pose.setRootMatrix(RigMatrix());
        pose.lookAt(0, Vector2D(0.0f, -10.0f));
        pose.updateWorld();
        const Vector2D tip = pose.getWorldTip(0);
        check(near(tip.x, 0.0f, 0.01f) && near(tip.y, -40.0f, 0.01f), "an aimed bone's tip is its length along the aim");
    }

    // ---- JSON ----
    {
        RigData data;
        buildArm(data);
        data.strName = "Arm";

        RigTextureRef texture;
        texture.strKey = "Arm/hand";
        texture.strPath = "rigs/arm/hand.png";
        texture.strNormalPath = "rigs/arm/hand_n.png";
        data.vecTexture.push_back(texture);

        RigSlotData slot;
        slot.strName = "hand";
        slot.nBone = 2;
        slot.strTexture = "Arm/hand";
        slot.pivot = Vector2D(0.25f, 0.75f);
        slot.scale = Vector2D(0.1f, 0.1f);
        slot.color.a = 0.5f;
        slot.bVisible = false;
        data.vecSlot.push_back(slot);

        RigAnimationData anim;
        anim.strName = "swing";
        anim.fDuration = 1.5f;
        anim.getTrack(1, RigChannel::ROTATE).setKey(0.0f, 0.0f, 0.0f, RigCurve::CUBIC_OUT);
        anim.getTrack(1, RigChannel::ROTATE).setKey(1.0f, 90.0f, 0.0f, RigCurve::BOUNCE_OUT);
        anim.getTrack(2, RigChannel::TRANSLATE).setKey(0.5f, 3.0f, -4.0f, RigCurve::STEPPED);
        anim.getTrack(2, RigChannel::SCALE).setKey(0.0f, 1.0f, 1.0f, RigCurve::LINEAR);
        anim.getTrack(2, RigChannel::SCALE).setKey(1.0f, 1.5f, 0.1f, RigCurve::LINEAR);
        data.vecAnimation.push_back(anim);

        const std::string strText = RigSerializer::toString(data);
        RigData back;
        std::string strError;
        check(RigSerializer::parse(strText.c_str(), strText.size(), back, strError), "a written rig parses again");

        check(back.strName == "Arm" && back.vecBone.size() == 3 && back.vecSlot.size() == 1 &&
            back.vecTexture.size() == 1 && back.vecAnimation.size() == 1, "JSON round trip keeps the counts");
        check(back.vecBone[2].nParent == 1 && near(back.vecBone[1].fRotation, 90.0f) && near(back.vecBone[2].pos.x, 20.0f),
            "JSON round trip keeps the bones");
        check(back.vecTexture[0].strKey == "Arm/hand" && back.vecTexture[0].strPath == "rigs/arm/hand.png" &&
            back.vecTexture[0].strNormalPath == "rigs/arm/hand_n.png" && back.vecTexture[0].strMaskPath.empty(),
            "JSON round trip keeps the textures and their optional maps");
        check(!back.vecSlot[0].bVisible, "JSON round trip keeps a hidden slot hidden");
        check(back.vecSlot[0].nBone == 2 && near(back.vecSlot[0].pivot.y, 0.75f) && near(back.vecSlot[0].scale.x, 0.1f) &&
            near(back.vecSlot[0].color.a, 0.5f), "JSON round trip keeps the slot (0.1 stays 0.1)");

        const RigTrack* pRotate = back.vecAnimation[0].findTrack(1, RigChannel::ROTATE);
        const RigTrack* pTranslate = back.vecAnimation[0].findTrack(2, RigChannel::TRANSLATE);
        check(pRotate && pRotate->vecKey.size() == 2 && pRotate->vecKey[1].ECurve == RigCurve::BOUNCE_OUT &&
            near(pRotate->vecKey[1].fValue[0], 90.0f), "JSON round trip keeps rotate keys and curves");
        check(pTranslate && pTranslate->vecKey.size() == 1 && pTranslate->vecKey[0].ECurve == RigCurve::STEPPED &&
            near(pTranslate->vecKey[0].fValue[1], -4.0f), "JSON round trip keeps translate keys");
        check(near(back.vecAnimation[0].fDuration, 1.5f), "JSON round trip keeps the duration");
        check(RigSerializer::toString(back) == strText, "writing what was read gives the same text");

        // errors: each one is refused with a message and leaves the target alone
        RigData target;
        target.strName = "untouched";
        const char* strNotJson = "{ not json";
        check(!RigSerializer::parse(strNotJson, std::strlen(strNotJson), target, strError) && !strError.empty() &&
            target.strName == "untouched", "text that is not JSON is refused");

        const char* strBadParent = "{ \"bones\": [ { \"name\": \"a\", \"parent\": \"nope\" } ] }";
        check(!RigSerializer::parse(strBadParent, std::strlen(strBadParent), target, strError) &&
            strError.find("nope") != std::string::npos, "an unknown parent is refused and named");

        const char* strBadCurve = "{ \"bones\": [ { \"name\": \"a\" } ], \"animations\": [ { \"name\": \"x\", \"bones\": [ "
            "{ \"bone\": \"a\", \"rotate\": [ { \"time\": 0, \"value\": 1, \"curve\": \"wobble\" } ] } ] } ] }";
        check(!RigSerializer::parse(strBadCurve, std::strlen(strBadCurve), target, strError) &&
            strError.find("wobble") != std::string::npos, "an unknown curve is refused and named");

        const char* strFuture = "{ \"version\": 2 }";
        check(!RigSerializer::parse(strFuture, std::strlen(strFuture), target, strError), "a newer file version is refused");

        const char* strWrongType = "{ \"bones\": [ { \"name\": \"a\", \"x\": \"left\" } ] }";
        check(!RigSerializer::parse(strWrongType, std::strlen(strWrongType), target, strError) &&
            strError.find("'x'") != std::string::npos, "a member of the wrong type is refused and named");

        const char* strEmpty = "{}";
        check(RigSerializer::parse(strEmpty, std::strlen(strEmpty), target, strError) && target.vecBone.empty(),
            "an empty object is an empty rig");
    }

    // ---- validate ----
    {
        RigData data;
        buildArm(data);
        std::string strError;
        check(data.validate(&strError), "a good rig validates");

        data.vecBone[1].nParent = 1;
        check(!data.validate(&strError), "a bone that is its own parent does not validate");
        data.vecBone[1].nParent = 0;

        RigSlotData slot;
        slot.strName = "s";
        slot.nBone = 9;
        data.vecSlot.push_back(slot);
        check(!data.validate(&strError), "a slot on a missing bone does not validate");
    }

    if (nFailed == 0)
    {
        SDL_Log("[RigSelfTest] all %d checks passed", nChecks);
    }
    else
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "[RigSelfTest] %d of %d checks FAILED", nFailed, nChecks);
    }
    return nFailed == 0;
}
