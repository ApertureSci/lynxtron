// Copyright 2026 The Lynxtron Authors. All rights reserved.
// Licensed under the Apache License Version 2.0.

import { root, useLynxGlobalEventListener, useState } from '@lynx-js/react';
import './style.css';

function box(left: number, top: number, width: number, height: number) {
  return {
    position: 'absolute' as const,
    left: `${left}px`,
    top: `${top}px`,
    width: `${width}px`,
    height: `${height}px`,
  };
}

function Scene() {
  const [updated, setUpdated] = useState(false);
  // UI picture export sends a sequence number after the first composite.
  // Change a material, disable another, and change a background independently.
  useLynxGlobalEventListener('onGlobalPropsChanged', () => {
    if ((lynx.__globalProps as { seq?: string }).seq) setUpdated(true);
  });
  return (
    <view style={{ ...box(0, 0, 512, 808), backgroundColor: '#000000' }}>
      {[0, 1, 2].map((i) => (
        <view
          key={i}
          className={['low', 'mid', 'high'][i]}
          style={box(8 + i * 168, 0, 160, 272)}
        >
          <view
            style={{ ...box(80, 0, 80, 272), backgroundColor: '#ffffff' }}
          />
          {[false, true].map((dark) => (
            <view
              key={String(dark)}
              flatten={false}
              style={box(0, dark ? 146 : 10, 160, 116)}
              className={dark ? 'panel dark' : 'panel'}
            >
              <view
                style={{ ...box(75, 54, 10, 8), backgroundColor: '#00ff00' }}
              />
            </view>
          ))}
        </view>
      ))}
      <view style={{ ...box(32, 326, 9, 9), backgroundColor: '#ffffff' }} />
      <view flatten={false} style={box(8, 282, 160, 116)} className="lens" />
      <view className={updated ? 'high' : 'low'} style={box(176, 282, 72, 116)}>
        <view flatten={false} style={box(0, 0, 72, 116)} className="switch" />
      </view>
      <view
        flatten={false}
        style={box(264, 282, 72, 116)}
        className={updated ? 'disabled' : 'default'}
      />
      <view
        style={{
          ...box(344, 282, 160, 116),
          backgroundColor: updated ? '#ffffff' : '#000000',
        }}
      />
      <view
        flatten={false}
        style={box(344, 282, 160, 116)}
        glass-tint={0.5}
        glass-dark={true}
      />
      {['clear', 'sidebar', 'menu', 'default'].map((name, i) => (
        <view
          key={name}
          className={name}
          flatten={false}
          style={box(16 + i * 124, 424, 100, 80)}
        >
          <view flatten={false} style={box(10, 10, 80, 60)} />
        </view>
      ))}
      <view
        flatten={false}
        className="priority default"
        style={box(16, 528, 100, 80)}
      />
      <view flatten={false} className="dock" style={box(140, 528, 100, 80)} />
      <view
        flatten={false}
        className={updated ? '' : 'default'}
        style={box(264, 528, 72, 80)}
      />
      <view style={{ ...box(368, 562, 9, 9), backgroundColor: '#ffffff' }} />
      <view flatten={false} className="flat" style={box(344, 510, 160, 116)} />
      {[
        '#f84348',
        '#ffae21',
        '#f9ed32',
        '#0bd571',
        '#00bfd9',
        '#1a58dd',
        '#883cea',
        '#d82794',
      ].map((color, i) => (
        <view
          key={color}
          style={{ ...box(i * 64, 640, 64, 168), backgroundColor: color }}
        />
      ))}
      <view flatten={false} className="prism" style={box(16, 664, 224, 120)} />
      <view
        flatten={false}
        className="frosted"
        style={box(272, 664, 224, 120)}
      />
    </view>
  );
}

root.render(<Scene />);
