# Third-Party Notices — Metronome (Beat Markers)

Metronome is free software: Copyright (C) 2026 Lucas Ho, licensed under the
**GNU Affero General Public License v3.0 or later** (see `LICENSE`).
Complete corresponding source code: <https://github.com/Panda-bit/metronome-uxp>

The native analysis engine (`mac/*/metronome-addon.uxpaddon`,
`win/x64/metronome-addon.uxpaddon`) statically links the components below.
All three binaries are built from the same Essentia revision; the Windows one
is compiled from the unmodified sources with `addon/essentia-msvc/` in the
source repository.
Full license texts not reproduced inline are in the `licenses/` folder next to
this file.

| Component | Version / revision | License | Where it is used |
|---|---|---|---|
| Essentia | commit `f6db1f605c72afc889cf0ac82048277a7c75a455` | AGPL-3.0-or-later | Beat tracking (native engine) |
| Kiss FFT 1.3.0 (bundled in Essentia) | as in the Essentia commit above | BSD-3-Clause | FFT backend (native engine) |
| Mersenne Twister, MTRand (bundled in Essentia) | as above | BSD-3-Clause | Random-number utility (native engine) |
| splineutil (bundled in Essentia) | as above | GNU LGPL | Spline algorithms (native engine) |
| Cephes Math Library, Bessel subset (bundled in Essentia) | as above | Cephes / Netlib terms | Special functions (native engine) |
| NNLS (bundled in Essentia) | as above | Distributed as part of Essentia | Non-negative least squares (native engine) |
| Template Numerical Toolkit (TNT) (bundled in Essentia) | as above | Public domain | Linear algebra (native engine) |
| Eigen | 5.0.1 (unmodified, header-only) | MPL-2.0 | Linear algebra (native engine) |
| Adobe UXP Hybrid Addon glue | as shipped in bolt-uxp | Adobe sample license | UXP ↔ C++ bridge (native engine) |
| bolt-uxp | `src/hybrid/src` | MIT | Source of the vendored Adobe glue files |

Operating-system libraries the engine links dynamically (Apple AudioToolbox,
CoreFoundation, CoreAudio, Accelerate, libc++, libSystem; Microsoft Media
Foundation, Microsoft Visual C++ Runtime) are System Libraries within the meaning
of AGPL-3.0 §1 and are not distributed with Metronome.

---

## Essentia

Copyright (C) 2006-2021 Music Technology Group - Universitat Pompeu Fabra

Essentia is free software: you can redistribute it and/or modify it under the
terms of the GNU Affero General Public License as published by the Free Software
Foundation (FSF), either version 3 of the License, or (at your option) any later
version. Full text: `LICENSE`.

- Source: <https://github.com/MTG/essentia>, commit
  `f6db1f605c72afc889cf0ac82048277a7c75a455` (unmodified)
- Build configuration: static, `--lightweight= --fft=KISS` — see
  `addon/scripts/build-essentia-macos.sh` in the Metronome source repository.
- No Essentia machine-learning models are used or distributed.

## Kiss FFT

Source: `src/3rdparty/kiss_fft130/` in the Essentia revision above.

```
Copyright (c) 2003-2010 Mark Borgerding

All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
    * Neither the author nor the names of any contributors may be used to endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Mersenne Twister (MTRand)

Source: `src/essentia/utils/MersenneTwister.h` in the Essentia revision above.

```
Copyright (C) 1997 - 2002, Makoto Matsumoto and Takuji Nishimura,
Copyright (C) 2000 - 2003, Richard J. Wagner
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.

  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in the
     documentation and/or other materials provided with the distribution.

  3. The names of its contributors may not be used to endorse or promote
     products derived from this software without specific prior written
     permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## splineutil

Source: `src/3rdparty/spline/` in the Essentia revision above. Author: John
Burkardt. "This code is distributed under the GNU LGPL license." Full text:
`licenses/LGPL-3.0.txt` (which incorporates `licenses/GPL-3.0.txt`). Its
complete source is part of the Essentia revision above, and Metronome's build
scripts allow relinking with a modified version.

## Cephes Math Library (Bessel subset)

Source: `src/3rdparty/cephes/bessel/` in the Essentia revision above
(`gamma`, `hyperg`, `iv`, `polevl`).

Copyright 1984, 1987, 1988, 1989, 1992, 2000 by Stephen L. Moshier.
Cephes Math Library, distributed via Netlib, freely redistributable with this
copyright notice retained.

## NNLS

Source: `src/3rdparty/nnls/` in the Essentia revision above. A C conversion
(from the NNLS-Chroma / Chordino project) of the Netlib FORTRAN routine NNLS by
Charles L. Lawson and Richard J. Hanson (Jet Propulsion Laboratory, 1973),
published in *Solving Least Squares Problems*, Prentice-Hall, 1974.
Distributed as part of Essentia under the AGPL-3.0-or-later.

## Template Numerical Toolkit (TNT)

Source: `src/essentia/utils/tnt/` in the Essentia revision above. Developed at
the National Institute of Standards and Technology (NIST) by employees of the
Federal Government; not subject to copyright protection in the United States
and in the public domain.

## Eigen

Eigen 5.0.1, used unmodified as a header-only library. Licensed under the
Mozilla Public License 2.0 — full text: `licenses/MPL-2.0.txt`.
Source code: <https://gitlab.com/libeigen/eigen>

## Adobe UXP Hybrid Addon glue

Files `addon/src/api/UxpAddonShared.h`, `addon/src/api/UxpAddonTypes.h`,
`addon/src/utilities/UxpAddon.{h,cpp}`, `addon/src/utilities/UxpTask.{h,cpp}`,
`addon/src/utilities/UxpValue.{h,cpp}` — unmodified, and NOT covered by
Metronome's AGPL license:

```
Copyright 2022 Adobe
All Rights Reserved.

NOTICE: Adobe permits you to use, modify, and distribute this file in
accordance with the terms of the Adobe license agreement accompanying
it.
```

## bolt-uxp

The Adobe glue files above were obtained from bolt-uxp
(<https://github.com/hyperbrew/bolt-uxp>, `src/hybrid/src/`).

```
MIT License

Copyright (c) Hyper Brew LLC

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
