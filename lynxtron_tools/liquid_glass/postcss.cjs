// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.

// The stock Lynx encoder removes properties outside its ID table. Transport
// only the desktop extension. Lynx promotes matching declarations to the
// native, non-inherited backdrop-filter property before variable substitution.
module.exports = {
  postcssPlugin: 'lynxtron-liquid-glass',
  Declaration: {
    'backdrop-filter'(decl) {
      if (/^(?:glass\(|var\(|none$)/.test(decl.value.trim())) {
        decl.prop = decl.important
          ? '--lynx-backdrop-filter-important'
          : '--lynx-backdrop-filter';
        decl.important = false;
      }
    },
  },
};
