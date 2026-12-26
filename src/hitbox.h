#ifndef HITBOX_H_GUARD
#define HITBOX_H_GUARD
#include <map>

struct Hitbox
{
	int xy[4];

	// All zero: an empty slot, not a box.
	bool isNull() const { return !xy[0] && !xy[1] && !xy[2] && !xy[3]; }
	// Top left / bottom right order, for boxes drawn with the mouse.
	void orderCorners()
	{
		if (xy[0] > xy[2]) { const int t = xy[0]; xy[0] = xy[2]; xy[2] = t; }
		if (xy[1] > xy[3]) { const int t = xy[1]; xy[1] = xy[3]; xy[3] = t; }
	}
};

template<template<typename> class Allocator = std::allocator>
using BoxList_T = std::map<int, Hitbox, std::less<int>, Allocator<std::pair<const int, Hitbox>>>;

using BoxList = BoxList_T<std::allocator>;

#endif /* HITBOX_H_GUARD */
