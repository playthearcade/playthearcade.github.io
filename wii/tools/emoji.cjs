#!/usr/bin/env node
// Emoji for a game's pack, from Noto Color Emoji, eight to a row, each 40 pixels: node tools/emoji.cjs <out.png> [--size=40] <emoji>...
'use strict';
const { chromium } = require('playwright'), [out, ...list] = process.argv.slice(2);
const P = /^--size=/.test(list[0]) ? +list.shift().slice(7) : 40;
(async () => {
  const b = await chromium.launch(), h = Math.ceil(list.length / 8) * P, p = await b.newPage({ viewport: { width: P * 8, height: h } });
  await p.setContent(`<style>html,body{margin:0;background:transparent}</style><div style="width:${P * 8}px;font:${P * .8}px/${P}px 'Noto Color Emoji'">` +
    list.map(e => `<div style="float:left;width:${P}px;height:${P}px;display:flex;align-items:center;justify-content:center;overflow:hidden">${e}</div>`).join('') + '</div>');
  await p.screenshot({ path: out, omitBackground: true, clip: { x: 0, y: 0, width: P * 8, height: h } });
  await b.close();
})();
