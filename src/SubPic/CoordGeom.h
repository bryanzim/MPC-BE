/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include <array>
#include <cstddef>


class Vector
{
public:
	float x, y, z;

	explicit Vector() noexcept { x = y = z = 0.0f; }
	Vector(const float x, const float y, const float z);
	void Set(const float x, const float y, const float z);

	[[nodiscard]] Vector Normal(const Vector& a, const Vector& b) const;
	[[nodiscard]] float Angle(const Vector& a, const Vector& b) const;
	[[nodiscard]] float Angle(const Vector& a) const;
	void Angle(float& u, float& v) const;   // returns spherical coords in radian, -M_PI_2 <= u <= M_PI_2, -M_PI <= v <= M_PI
	[[nodiscard]] Vector Angle() const;                   // does like prev., returns 'u' in 'ret.x', and 'v' in 'ret.y'

	[[nodiscard]] Vector Unit() const;
	[[nodiscard]] Vector& Unitalize();
	[[nodiscard]] float Length() const;
	[[nodiscard]] float Sum() const;                      // x + y + z
	[[nodiscard]] float CrossSum() const;                 // xy + xz + yz
	[[nodiscard]] Vector Cross() const;                   // xy, xz, yz
	[[nodiscard]] Vector Pow(const float exp) const;

	[[nodiscard]] Vector& Min(const Vector& a);
	[[nodiscard]] Vector& Max(const Vector& a);
	[[nodiscard]] Vector Abs() const;

	[[nodiscard]] Vector Reflect(const Vector& n) const;
	[[nodiscard]] Vector Refract(const Vector& n, const float nFront, const float nBack, float* const nOut = nullptr) const;
	[[nodiscard]] Vector Refract2(const Vector& n, const float nFrom, const float nTo, float* const nOut = nullptr) const;

	Vector operator - () const;
	float& operator [](std::size_t i);

	float operator | (const Vector& v) const;   // dot
	Vector operator % (const Vector& v) const;  // cross

	bool operator == (const Vector& v) const;
	bool operator != (const Vector& v) const;

	Vector operator + (float d) const;
	Vector operator + (const Vector& v) const;
	Vector operator - (float d) const;
	Vector operator - (const Vector& v) const;
	Vector operator * (float d) const;
	Vector operator * (const Vector& v) const;
	Vector operator / (float d) const;
	Vector operator / (const Vector& v) const;
	Vector& operator += (float d);
	Vector& operator += (const Vector& v);
	Vector& operator -= (float d);
	Vector& operator -= (Vector& v);
	Vector& operator *= (float d);
	Vector& operator *= (const Vector& v);
	Vector& operator /= (float d);
	Vector& operator /= (const Vector& v);

	template<typename T> static float DegToRad(const T angle) { return static_cast<float>((angle * M_PI / 180)); }
};

class Ray
{
public:
	Vector p, d;

	explicit Ray() = default;
	Ray(const Vector& p, const Vector& d);
	void Set(const Vector& p, const Vector& d);

	[[nodiscard]] float GetDistanceFrom(const Ray& r) const;      // r = plane
	[[nodiscard]] float GetDistanceFrom(const Vector& v) const;   // v = point

	Vector operator [](float t) const;
};

class XForm
{
	class Matrix
	{
	public:
		std::array<std::array<float, 4U>, 4U> mat{};

		explicit Matrix();

		Matrix operator * (const Matrix& m) const;
		Matrix& operator *= (Matrix& m);
		bool operator == (const Matrix& m) const;
	} m;

	bool m_isWorldToLocal;

public:
	explicit XForm() : m_isWorldToLocal{false} {}
	XForm(const Ray& r, const Vector& s, const bool isWorldToLocal = true);

	void operator *= (const Vector& s);         // scale
	void operator += (const Vector& t);         // translate
	void operator <<= (const Vector& r);        // rotate

	void operator /= (const Vector& s);         // scale
	void operator -= (const Vector& t);         // translate
	void operator >>= (const Vector& r);        // rotate

	bool operator == (const XForm& x) const;    // compare
	bool operator != (const XForm& x) const;

	// transformations
	Vector operator < (const Vector& n) const;  // normal
	Vector operator << (const Vector& v) const; // vector
	Ray operator << (const Ray& r) const;       // ray
};
