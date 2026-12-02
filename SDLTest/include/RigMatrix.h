#pragma once
#include "Vector2D.h"
#include <cmath>

// ---------------------------------------------------------------------------
// RigMatrix: a 2D affine transform, the "world transform" of a bone.
//
//   x' = a * x + c * y + tx
//   y' = b * x + d * y + ty
//
// Space: Y DOWN, like the game world and SDL. Rotation is in degrees and
// POSITIVE = COUNTER-CLOCKWISE ON SCREEN, the same convention as
// AGameObject::getRot() (SpriteRenderer negates it for SDL). A bone's local x axis is
// where the bone points.
//
// Header only: these are the per-bone hot path (O(1) each, a few multiplications).
// ---------------------------------------------------------------------------
static const float RIG_DEG_TO_RAD = 0.017453292519943295f;
static const float RIG_RAD_TO_DEG = 57.29577951308232f;

struct RigMatrix
{
    float a;
    float b;
    float c;
    float d;
    float tx;
    float ty;

    RigMatrix() : a(1.0f), b(0.0f), c(0.0f), d(1.0f), tx(0.0f), ty(0.0f) {}

    // local transform from position, rotation (degrees, CCW on screen) and scale
    static RigMatrix fromTRS(const Vector2D& pos, float fRotation, const Vector2D& scale)
    {
        const float fRad = fRotation * RIG_DEG_TO_RAD;
        const float fCos = std::cos(fRad);
        const float fSin = std::sin(fRad);

        RigMatrix m;
        m.a = fCos * scale.x;
        m.b = -fSin * scale.x;
        m.c = fSin * scale.y;
        m.d = fCos * scale.y;
        m.tx = pos.x;
        m.ty = pos.y;
        return m;
    }

    // parent * local: the result maps a point of the child space into the space of the parent's parent
    RigMatrix operator*(const RigMatrix& local) const
    {
        RigMatrix m;
        m.a = a * local.a + c * local.b;
        m.b = b * local.a + d * local.b;
        m.c = a * local.c + c * local.d;
        m.d = b * local.c + d * local.d;
        m.tx = a * local.tx + c * local.ty + tx;
        m.ty = b * local.tx + d * local.ty + ty;
        return m;
    }

    Vector2D transformPoint(const Vector2D& p) const
    {
        return Vector2D(a * p.x + c * p.y + tx, b * p.x + d * p.y + ty);
    }

    // direction only, no translation
    Vector2D transformVector(const Vector2D& v) const
    {
        return Vector2D(a * v.x + c * v.y, b * v.x + d * v.y);
    }

    // identity when the matrix cannot be inverted (a scale of 0)
    RigMatrix inverse() const
    {
        const float fDet = a * d - b * c;
        if (std::fabs(fDet) < 1e-12f) return RigMatrix();

        RigMatrix m;
        m.a = d / fDet;
        m.b = -b / fDet;
        m.c = -c / fDet;
        m.d = a / fDet;
        m.tx = -(m.a * tx + m.c * ty);
        m.ty = -(m.b * tx + m.d * ty);
        return m;
    }

    // degrees, CCW on screen, of the x axis
    float getRotation() const { return std::atan2(-b, a) * RIG_RAD_TO_DEG; }

    Vector2D getPosition() const { return Vector2D(tx, ty); }
};
