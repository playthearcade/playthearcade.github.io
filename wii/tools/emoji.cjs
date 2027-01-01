#!/usr/bin/env node
// Emoji for a game's pack, from Noto Color Emoji, eight to a row, each 40 pixels: node tools/emoji.cjs <out.png> <emoji>...
'use strict';
const { chromium } = require('playwright'), [out, ...list] = process.argv.slice(2);
(async () => {
  const b = await chromium.launch(), h = Math.ceil(list.length / 8) * 40, p = await b.newPage({ viewport: { width: 320, height: h } });
  await p.setContent(`<style>html,body{margin:0;background:transparent}</style><div style="width:320px;font:32px/40px 'Noto Color Emoji'">` +
    list.map(e => `<div style="float:left;width:40px;height:40px;display:flex;align-items:center;justify-content:center;overflow:hidden">${e}</div>`).join('') + '</div>');
  await p.screenshot({ path: out, omitBackground: true, clip: { x: 0, y: 0, width: 320, height: h } });
  await b.close();
})();
