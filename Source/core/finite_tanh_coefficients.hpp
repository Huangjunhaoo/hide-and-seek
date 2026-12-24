#pragma once
// Mathematical coefficients adapted from public fdlibm s_expm1.c.
// Copyright (C) 2004 Sun Microsystems, Inc. See LICENSE.fdlibm.txt.
namespace lf_finite_tanh::detail {
inline constexpr double ln2_hi=0x1.62e42fee00000p-1;
inline constexpr double ln2_lo=0x1.a39ef35793c76p-33;
inline constexpr double invln2=0x1.71547652b82fep+0;
inline constexpr double Q1=-0x1.11111111110f4p-5;
inline constexpr double Q2=0x1.a01a019fe5585p-10;
inline constexpr double Q3=-0x1.4ce199eaadbb7p-14;
inline constexpr double Q4=0x1.0cfca86e65239p-18;
inline constexpr double Q5=-0x1.afdb76e09c32dp-23;
}
