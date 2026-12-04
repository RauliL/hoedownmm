#pragma once

// int and unsigned overloads are both required. An int parameter is not
// selected for an unsigned operand, and unsigned is not selected for an
// int literal.
#define HOEDOWN_DEFINE_FLAG_OPERATORS(Enum) \
	constexpr Enum operator|(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator&(Enum a, Enum b) { \
		return static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
	} \
	constexpr Enum operator~(Enum a) { \
		return static_cast<Enum>(~static_cast<unsigned>(a)); \
	} \
	constexpr Enum &operator|=(Enum &a, Enum b) { return a = a | b; } \
	constexpr Enum &operator&=(Enum &a, Enum b) { return a = a & b; } \
	constexpr Enum &operator|=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, int b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & static_cast<unsigned>(b)); \
		return a; \
	} \
	constexpr Enum &operator|=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) | b); \
		return a; \
	} \
	constexpr Enum &operator&=(Enum &a, unsigned b) { \
		a = static_cast<Enum>(static_cast<unsigned>(a) & b); \
		return a; \
	} \
	constexpr bool any(Enum value) { \
		return static_cast<unsigned>(value) != 0; \
	}
