---
id: api-cydsp
title: CyDSP
description: All public DSP modules through one include.
section: API reference
kind: api
order: 1119
revision: 1
parent: api
---

All public DSP modules through one include.

## Include {#include}

```cpp
#include <cydsp/CyDSP.h>
```

[Usage and contracts](doc:overview) · [Common processing rules](doc:contracts)

This umbrella header includes the numerical CyDSP modules. Include cydsp/spatial/Sofa.h separately for optional asset/import APIs. Use individual headers to reduce inclusion costs.
