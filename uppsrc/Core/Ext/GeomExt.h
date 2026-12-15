template<class T> inline bool IsPositive(const T& o);
template<>        inline bool IsPositive(const Size& o) { return o.cx > 0 && o.cy > 0; }

inline bool IsFilePosLess(const Point& a, const Point& b)
{
	return a.y != b.y ? a.y < b.y : a.x < b.x;
}

inline bool IsFilePosLessOrEqual(const Point& a, const Point& b)
{
	return a.y != b.y ? a.y <= b.y : a.x <= b.x;
}

inline bool IsFilePosGreater(const Point& a, const Point& b)
{
	return a.y != b.y ? a.y > b.y : a.x > b.x;
}

inline bool IsRangesOverlapping(const Point& begin0, const Point& end0,
	                              const Point& begin1, const Point& end1)
{
	bool begin_less = IsFilePosLessOrEqual(begin0, begin1);
	bool end_greater = IsFilePosLessOrEqual(end1, end0);
	bool begin1_less = IsFilePosLess(begin1, end0);
	bool end1_greater = IsFilePosLess(begin0, end1);
	bool begin1_in_between = begin_less && begin1_less;
	bool end1_in_between = end_greater && end1_greater;
	bool is_1_subset = begin_less && end_greater;
	bool is_0_subset = !begin_less && !end_greater;
	return begin1_in_between || end1_in_between || is_1_subset || is_0_subset;
}

inline bool IsSubset(const Point& begin0, const Point& end0,
	                   const Point& begin1, const Point& end1)
{
	return IsFilePosLessOrEqual(begin0, begin1) && IsFilePosLessOrEqual(end1, end0);
}

// 2D segment helpers (the 3D types Point3_/Size3_/Vol_/Cub_ live in OuluBSD/UppGeometry Core/Cuboid).
Pointf Intersect(const Pointf& a, const Pointf& b, const Pointf& c, const Pointf& d);
bool IsColliding(Pointf a, Pointf b, Pointf c, Pointf d);

template <class T>
double GetSignedArea(const T& a, const T& b, const T& c) {
	double area = 0;
	area += (a.x * b.y - b.x * a.y);
	area += (b.x * c.y - c.x * b.y);
	area += (c.x * a.y - a.x * c.y);
	return area * 0.5;
}

template <class I, class R=typename I::Pt> R FirstCorner(const I&);
template <> inline Point FirstCorner(const Rect& r) {return r.TopLeft();}

#ifdef _WIN32
#ifndef near
#define near
#endif
#ifndef far
#define far
#endif
#endif
