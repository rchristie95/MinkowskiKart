// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The tracks on offer in the menu. track is there at once or comes from load(signal), which fetches the data only when the track is chosen.
// What a track object holds is written in track.js. laps is the usual number of laps. The outline of the Nürburgring is made from
// OpenStreetMap data (© OpenStreetMap contributors, ODbL), see LICENSE.txt.
import{MOBIUS}from"./track.js";
const pic=s=>`<svg viewBox="0 0 120 72" aria-hidden="true" fill="none" stroke-linejoin="round" stroke-linecap="round">${s}</svg>`,ring="M60 36C44 12 12 12 12 36S44 60 60 36S108 12 108 36S76 60 60 36";
export const TRACKS=[
 {id:"mobius",name:MOBIUS.name,laps:MOBIUS.LAPS,lapTime:{20:82,35:29,100:31},track:MOBIUS,about:"A one-sided road in space, 1 km a lap.",pic:pic(`<path d="${ring}" stroke="#2d8f8c" stroke-width="11"/><path d="M60 36C76 12 108 12 108 36S76 60 60 36" stroke="#7a4fc0" stroke-width="11"/><path d="${ring}" stroke="#ffb347" stroke-width="1.5" stroke-dasharray="4 5"/>`)},
 {id:"nurburgring",name:"Nürburgring GP",laps:1,lapTime:{20:265,35:90,100:92},credit:true,about:"Hills, forest, a tight hairpin, 3.5 km a lap.",load:signal=>import("./nurburgring-view.js").then(m=>m.nurburgring(signal)),
  pic:pic(`<path d="M79.7 22.4L77.3 24.8L75.0 27.2L72.6 29.5L70.3 31.9L67.9 34.3L65.6 36.7L63.2 39.1L60.8 41.5L58.3 43.8L55.7 45.8L52.9 47.7L49.9 48.5L50.0 45.3L51.4 42.3L52.6 39.2L51.5 36.1L48.5 34.9L45.2 35.2L41.9 36.0L39.0 37.5L38.4 40.5L41.4 41.7L44.3 43.0L44.5 46.3L44.1 49.6L43.5 52.9L42.9 56.2L42.2 59.5L41.2 62.7L40.1 65.9L37.7 68.0L35.2 66.3L35.5 63.0L36.4 59.8L37.4 56.6L38.4 53.4L37.9 50.2L35.0 48.5L31.9 47.1L28.9 45.7L27.1 42.9L27.7 39.7L29.8 37.0L31.9 34.5L34.1 31.9L36.2 29.3L38.3 26.7L40.5 24.1L42.6 21.5L45.3 19.5L48.4 18.3L51.7 17.4L54.9 16.6L58.1 15.7L61.4 14.9L64.6 14.0L67.9 13.1L71.1 12.3L73.8 10.6L75.5 7.8L78.5 6.5L81.7 5.5L85.0 4.7L88.3 4.0L91.5 4.4L92.9 7.4L91.4 10.3L89.1 12.7L86.7 15.2L84.4 17.6L82.1 20.0Z" stroke="#39ff88" stroke-width="3.4"/><path d="M77.4 20.4L82 24.5" stroke="#fff" stroke-width="2.4"/>`)}];
