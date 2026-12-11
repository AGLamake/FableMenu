#pragma once
#include <math.h>
#include <list>
#include <vector>

class CBaseClass {

};

class CVector
{
public:
	float X, Y, Z;
	CVector(void) {}
	CVector(float a, float b, float c)
	{
		X = a;
		Y = b;
		Z = c;
	}
	float Heading(void) const { return atan2f(-X, Y); }
	float Magnitude(void) const { return sqrtf(X * X + Y * Y + Z * Z); }
	float MagnitudeSqr(void) const { return X * X + Y * Y + Z * Z; }
	float Magnitude2D(void) const { return sqrtf(X * X + Y * Y); }
	float MagnitudeSqr2D(void) const { return X * X + Y * Y; }
	void Normalise();

	const CVector& operator+=(CVector const& right) {
		X += right.X;
		Y += right.Y;
		Z += right.Z;
		return *this;
	}

	const CVector& operator+=(float const& right) {
		X += right;
		Y += right;
		Z += right;
		return *this;
	}

	const CVector& operator-=(CVector const& right) {
		X -= right.X;
		Y -= right.Y;
		Z -= right.Z;
		return *this;
	}

	const CVector& operator*=(float right) {
		X *= right;
		Y *= right;
		Z *= right;
		return *this;
	}

	const CVector& operator/=(float right) {
		X /= right;
		Y /= right;
		Z /= right;
		return *this;
	}

	CVector operator-() const {
		return CVector(-X, -Y, -Z);
	}
};

inline CVector operator+(const CVector& left, const CVector& right)
{
	return CVector(left.X + right.X, left.Y + right.Y, left.Z + right.Z);
}

inline CVector operator-(const CVector& left, const CVector& right)
{
	return CVector(left.X - right.X, left.Y - right.Y, left.Z - right.Z);
}

inline CVector operator*(const CVector& left, float right)
{
	return CVector(left.X * right, left.Y * right, left.Z * right);
}

inline CVector operator*(float left, const CVector& right)
{
	return CVector(left * right.X, left * right.Y, left * right.Z);
}

inline CVector operator/(const CVector& left, float right)
{
	return CVector(left.X / right, left.Y / right, left.Z / right);
}

CVector CrossProduct(const CVector& v1, const CVector& v2);

struct RHSet
{
	CVector Up;
	CVector Forward;
};

class CRGBAColour
{
public:
	unsigned char B, G, R, A;
	CRGBAColour(void) {};
	CRGBAColour(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
};

class CRGBAFloat
{
public:
	float R, G, B, A;
	CRGBAFloat(void) {};
	CRGBAFloat(float r, float g, float b, float a);

	CRGBAColour GetUINTColor();
};

// A std::list as the game stores it: pointer to the sentinel node and a count
template <class T>
struct GameList {
	struct Node {
		Node* next;
		Node* prev;
		T value;
	};
	Node* head;
	size_t size;
};

// Walks a game list from its sentinel, stops after limit nodes in case the list is damaged.
// The callback gets each non-null value; a false result ends the walk.
template <class T, class Callback>
void ForEachInList(const GameList<T>* list, int limit, Callback callback)
{
	if (!list || !list->head)
		return;
	const typename GameList<T>::Node* head = list->head;
	const typename GameList<T>::Node* node = head->next;
	for (int count = 0; node && node != head && count < limit; ++count, node = node->next)
	{
		if (node->value && !callback(node->value))
			return;
	}
}

class CWideString
{
public:
	int unk;
	wchar_t* str;
	CWideString(wchar_t* string);
	CWideString();
	~CWideString();
	CWideString(const CWideString&) = delete;
	CWideString& operator=(const CWideString&) = delete;

	wchar_t* GetWideStringData();
};

class CCharString {
public:
	int unk;
	char* str;
	CCharString(char* _str);
	CCharString();
	~CCharString();
	CCharString(const CCharString&) = delete;
	CCharString& operator=(const CCharString&) = delete;

	char* GetStringData();
};

class CDefString {
public:
	int tablePos;
	CDefString();
	static CCharString* GetString(CCharString* a2, int a3);
};

CBaseClass* GameMalloc(unsigned int size);

// Sizes of the game's own objects, as the game allocates them in Fable.exe: the
// constructors write up to these offsets. A creature action is the 0xA8 bytes of
// CCreatureActionBase and, for most, a pointer after them; the margin is free
namespace GameSize {
constexpr unsigned int PlayAnimation = 0x28;
constexpr unsigned int CreatureAction = 200;
}