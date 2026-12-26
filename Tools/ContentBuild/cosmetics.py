"""Weapon finishes and cases: the one table that build_materials.py and build_data.py both read.

Every finish is an original procedural pattern computed in the material from the mesh's own coordinates, so it needs
no textures and no UV layout. Themes stay with the game: tide, charts, shipyards, foundries. Nothing here reproduces
a finish, name or rarity scheme of another game.

Patterns (the `pattern` value selects a branch in M_Tac_Skin):
  0 solid      one colour, grain only
  1 blotch     two noise thresholds: colour B patches on A, optional C flecks (bands > 0)
  2 stripes    bands across `dir`, optionally bent by noise (warp)
  3 cells      tiles of A..B with seams in C
  4 fade       A to B along `dir`, C in the middle (bands > 0)
  5 contours   depth chart: stepped bands A..B with contour lines in C
  6 marble     folded noise, veins in C, can flow over time
  7 sonar      rings around the point `dir` (cm) travelling outwards
  8 blocks     square pixels of A and B, a few in C
"""

RARITIES = ['Ripple', 'Swell', 'Surge', 'Breaker', 'Maelstrom']

CASES = [
    dict(id='Tideline', name='TIDELINE CASE', color='2FB5AC',
         text='The first series. Charts, kelp, buoys and what the tide brings in.'),
    dict(id='Foundry', name='FOUNDRY CASE', color='E0892B',
         text='The second series. Primer, hazard paint, temper colours and molten steel.'),
]

# Weights per rarity, in the order of RARITIES. Shown to the player as odds before every opening.
WEIGHTS = [62.0, 23.0, 10.0, 3.4, 1.6]


def finish(id, name, weapon, rarity, case, pattern, a, b='000000', c='000000', scale=0.1, balance=0.5, sharp=1.0, warp=0.0, flow=0.0, bands=0.0,
           dir=(1, 0, 0), metal=(0.05, 0.05), rough=(0.6, 0.6), glow=None, strength=0.0, pulse=0.0, wear=0.35, accent=None, text=''):
    return dict(id=id, name=name, weapon=weapon, rarity=rarity, case=case, pattern=pattern, a=a, b=b, c=c, scale=scale, balance=balance, sharp=sharp,
                warp=warp, flow=flow, bands=bands, dir=dir, metal=metal, rough=rough, glow=glow, strength=strength, pulse=pulse, wear=wear,
                accent=accent, text=text)


SKINS = [
    # ---- Tideline
    finish('HarbourPrimer', 'Harbour Primer', 'Sanderling9', 'Ripple', 'Tideline', 0, '8E3A26', rough=(0.78, 0.78), wear=0.55, accent='C9C3B5',
           text='Red oxide, straight from the tin. It will be painted properly one day.'),
    finish('KelpBed', 'Kelp Bed', 'PloverC', 'Ripple', 'Tideline', 1, '3E4A2E', '6B7339', '1F2A1E', scale=0.09, balance=0.52, sharp=1.6, warp=0.8, bands=1.0,
           rough=(0.72, 0.7), text='Three greens, picked from the shallows at low water.'),
    finish('BuoyStripe', 'Buoy Stripe', 'BitternP12', 'Ripple', 'Tideline', 2, 'D9D4C7', 'D2531E', scale=0.11, balance=0.5, sharp=1.2, dir=(1, 0, 0.35),
           rough=(0.5, 0.5), accent='1E1E1E', text='Banded like a channel marker. Hard to lose, hard to miss.'),
    finish('DrydockGrey', 'Drydock Grey', 'Turnstone50', 'Ripple', 'Tideline', 8, '59626B', '3A4148', '8A949B', scale=0.42, balance=0.5, bands=1.0,
           rough=(0.66, 0.6), text='Leftover hull paint in every shade the yard had.'),
    finish('Barnacle', 'Barnacle', 'DunlinB3', 'Swell', 'Tideline', 3, 'C9C2AE', '9E9682', '2A2722', scale=0.32, balance=0.06, sharp=1.2, warp=0.3,
           rough=(0.82, 0.75), wear=0.2, text='Grown over during a winter at anchor and never scraped.'),
    finish('LowTide', 'Low Tide', 'KittiwakeRF', 'Swell', 'Tideline', 4, 'C8B48A', '1C7A76', '6EA79A', scale=0.03, balance=0.45, warp=0.35, bands=1.0,
           dir=(1, 0, 0.2), rough=(0.55, 0.45), text='Wet sand at the stock, open water at the muzzle.'),
    finish('PilotChart', 'Pilot Chart', 'OspreyTR', 'Swell', 'Tideline', 5, 'D6E2E0', '8FB6C4', '2B4C63', scale=0.035, balance=1.0, sharp=1.0, bands=7.0,
           rough=(0.6, 0.6), wear=0.25, text='Every shoal between the breakwater and the gantry cranes, to scale.'),
    finish('BrineMarble', 'Brine Marble', 'PetrelAR', 'Surge', 'Tideline', 6, 'E6EBE6', '2E8C88', '0F1E22', scale=0.06, balance=0.52, sharp=1.4, warp=1.4, bands=3.0,
           metal=(0.0, 0.1), rough=(0.3, 0.35), accent='0F1E22', text='Salt crystallised in the paint and polished to a shine.'),
    finish('SignalFlare', 'Signal Flare', 'Gannet50', 'Surge', 'Tideline', 4, 'F04A1C', 'F2B233', 'FFE7B0', scale=0.05, balance=0.35, bands=1.0,
           dir=(1, 0, 0), metal=(0.6, 0.6), rough=(0.28, 0.25), accent='2A1208', text='Candy coat over bright metal: red at the grip, flame at the muzzle.'),
    finish('SonarPing', 'Sonar Ping', 'CormorantBR', 'Breaker', 'Tideline', 7, '0E2622', '153A33', '43F5C1', scale=0.18, balance=1.2, flow=0.5,
           dir=(30, 0, 8), rough=(0.4, 0.4), glow='43F5C1', strength=6.0, pulse=0.0, wear=0.15, accent='0B1513',
           text='A ping goes out from the receiver every few seconds. Nothing answers.'),
    finish('Abyssal', 'Abyssal', 'TernDM', 'Breaker', 'Tideline', 3, '07131F', '102A40', '38B6FF', scale=0.26, balance=0.05, sharp=1.0, warp=0.6,
           rough=(0.35, 0.4), glow='38B6FF', strength=5.0, pulse=1.6, wear=0.1, accent='06101A',
           text='Coated in something that glows faintly where the light never reaches.'),
    finish('Maelstrom', 'Maelstrom', 'AlbatrossLR', 'Maelstrom', 'Tideline', 6, '1B1036', '1F7C8C', 'B8F2FF', scale=0.045, balance=0.5, sharp=1.1, warp=2.2,
           flow=0.12, bands=4.0, metal=(0.3, 0.3), rough=(0.25, 0.2), glow='7FE6FF', strength=3.0, pulse=0.8, wear=0.05, accent='B8F2FF',
           text='The water turns, slowly, and never stops turning.'),
    finish('Bioluminescent', 'Bioluminescent', 'Skua', 'Maelstrom', 'Tideline', 5, '06121A', '0B2A36', '6CFFE0', scale=0.12, balance=1.2, bands=6.0, flow=0.25,
           rough=(0.3, 0.3), glow='6CFFE0', strength=7.0, pulse=1.1, wear=0.05, accent='0A1E26',
           text='Night swimmers leave trails like this behind them.'),
    finish('Riptide', 'Riptide', 'Skua', 'Maelstrom', 'Tideline', 4, 'D9E4E8', '1E5BD6', '7DE3FF', scale=0.06, balance=0.1, warp=0.6, bands=1.0,
           metal=(1.0, 0.95), rough=(0.12, 0.18), wear=0.0, accent='0E1A2A', text='Polished steel running into deep anodised blue.'),

    # ---- Foundry
    finish('HazardTape', 'Hazard Tape', 'Sanderling9', 'Ripple', 'Foundry', 2, 'F2C230', '17181A', scale=0.18, balance=0.5, sharp=1.2, dir=(1, 0, 1),
           rough=(0.55, 0.6), wear=0.45, text='Yellow and black, because it worked for everything else in the yard.'),
    finish('Galvanised', 'Galvanised', 'Turnstone50', 'Ripple', 'Foundry', 3, 'A7ADAF', '8A9194', '6E7578', scale=0.45, balance=0.03, sharp=0.8,
           metal=(0.85, 0.85), rough=(0.42, 0.5), wear=0.1, text='Dipped in zinc. The spangle comes free with it.'),
    finish('ShipyardCamo', 'Shipyard Camo', 'PetrelAR', 'Ripple', 'Foundry', 8, '6D7A83', '3E4A55', 'A9B6BF', scale=0.28, balance=0.48, bands=1.0,
           rough=(0.65, 0.6), text='Squares of grey to break up the outline against steel walls.'),
    finish('RedLead', 'Red Lead', 'Gannet50', 'Ripple', 'Foundry', 1, '9C3A22', '7A2B19', scale=0.08, balance=0.55, sharp=0.6, warp=0.5, rough=(0.8, 0.75),
           wear=0.6, text='The colour every ship is before it is a colour.'),
    finish('WeldBead', 'Weld Bead', 'PloverC', 'Swell', 'Foundry', 2, '3B3F43', 'B8893E', scale=0.55, balance=0.72, sharp=1.0, warp=0.25, dir=(1, 0, 0),
           metal=(0.6, 0.9), rough=(0.55, 0.3), text='Seam after seam, laid down by a patient hand.'),
    finish('RustBloom', 'Rust Bloom', 'BitternP12', 'Swell', 'Foundry', 1, '5E5F5A', 'A0522D', '6E3018', scale=0.11, balance=0.56, sharp=1.3, warp=1.0, bands=1.0,
           rough=(0.6, 0.85), text='Left out in the rain, on purpose, for a year.'),
    finish('Dazzle', 'Dazzle', 'AlbatrossLR', 'Swell', 'Foundry', 2, 'E8E8E2', '1B1D21', scale=0.07, balance=0.5, sharp=1.3, warp=1.6, dir=(1, 0, 0.6),
           rough=(0.55, 0.55), accent='1B1D21', text='Broken lines that make it hard to judge the angle. Worked on ships, too.'),
    finish('AnodisedCobalt', 'Anodised Cobalt', 'KittiwakeRF', 'Surge', 'Foundry', 0, '1F4FB8', metal=(0.9, 0.9), rough=(0.24, 0.24), wear=0.25,
           accent='C7CCD6', text='Electrically coloured, deep blue and very hard wearing.'),
    finish('HeatTreated', 'Heat Treated', 'OspreyTR', 'Surge', 'Foundry', 4, 'B9BDC2', '3A55C9', 'D2A24C', scale=0.028, balance=0.15, warp=0.2, bands=1.0,
           metal=(1.0, 1.0), rough=(0.2, 0.22), wear=0.1, accent='1C1E22', text='Straw, bronze and blue: the colours steel turns on its way to hard.'),
    finish('Furnace', 'Furnace', 'DunlinB3', 'Breaker', 'Foundry', 3, '141210', '231A14', 'FF7A1A', scale=0.28, balance=0.07, sharp=1.0, warp=0.4,
           rough=(0.7, 0.65), glow='FF6A10', strength=8.0, pulse=2.2, wear=0.05, accent='2A1408', text='Cooled on the outside. Only on the outside.'),
    finish('Tempest', 'Tempest', 'CormorantBR', 'Breaker', 'Foundry', 6, '2E3338', '7A8590', 'E5F0FF', scale=0.05, balance=0.5, sharp=1.3, warp=1.8, bands=5.0,
           flow=0.06, rough=(0.45, 0.4), glow='BFD8FF', strength=2.5, pulse=3.0, wear=0.1, accent='E5F0FF', text='Storm cloud over the slipway, lit from inside.'),
    finish('Molten', 'Molten', 'TernDM', 'Maelstrom', 'Foundry', 6, '120B08', '5A1F0C', 'FFB13D', scale=0.05, balance=0.58, sharp=1.2, warp=2.0, bands=3.0,
           flow=0.18, metal=(0.2, 0.2), rough=(0.5, 0.35), glow='FF7A1A', strength=9.0, pulse=0.7, wear=0.0, accent='FFB13D',
           text='Poured an hour ago. Still moving.'),
    finish('ForgeLayers', 'Forge Layers', 'Skua', 'Maelstrom', 'Foundry', 5, '8C9197', 'C8CDD2', '3A3F45', scale=0.16, balance=0.9, sharp=1.0, bands=9.0,
           metal=(1.0, 1.0), rough=(0.22, 0.3), wear=0.0, accent='2B2420', text='Hundreds of folded layers, etched until every one shows.'),
    finish('ArcStrike', 'Arc Strike', 'Skua', 'Maelstrom', 'Foundry', 7, '101418', '1A2028', 'A6C8FF', scale=0.4, balance=1.0, flow=1.4, dir=(18, 0, 0),
           rough=(0.3, 0.3), glow='9FC3FF', strength=9.0, pulse=6.0, wear=0.0, accent='A6C8FF', text='The blade hums. Do not touch the edge, or the rest of it.'),
]

FINISH_IDS = [entry['id'] for entry in SKINS]
assert len(FINISH_IDS) == len(set(FINISH_IDS)), 'duplicate finish id'
