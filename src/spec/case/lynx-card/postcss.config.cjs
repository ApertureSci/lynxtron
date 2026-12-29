// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.
module.exports = {
  plugins:
    process.env.LYNX_CARD === 'liquid-glass'
      ? [require('../../../../lynxtron_tools/liquid_glass/postcss.cjs')]
      : [],
};
