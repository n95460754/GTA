# Game design: Solmar Bay

## Premise
Cal Reyes comes back to Solmar Bay after five years away. Marisol Vega, who runs the Sunrise Diner on the
Ocean Strip, still has friends who need a reliable driver. The city has grown: the towers are taller and
the port is busier.

## Characters (original)
- **Cal Reyes**: the player. A driver with a past.
- **Marisol Vega**: diner owner and fixer; the story's main mission giver.
- **Dex Okafor**: mechanic in Palmetto Heights; runs the garage (repairs, resprays, engine upgrades).
- **Vivian Cruz**: owner of Club Pulse on the Ocean Strip; available only at night.

## Story missions
| # | Title | Giver | Gameplay | Reward |
|---|---|---|---|---|
| 1 | Homecoming | Marisol | Dialogue → take her coupe → drive to Dex's garage | $500 |
| 2 | Shakedown Run | Dex | Timed checkpoint run to the Strip and back in a sports car | $800 |
| 3 | Hot Cargo | Marisol | Go to the port, steal a van, gain 2 stars, lose them, deliver to Ironside | $1,500 |
| 4 | Neon Nights | Vivian | Night only: street race down the Strip | $2,000 |
| 5 | Island Run | Marisol | Cross the causeway, take a speedboat, sail to the port against the clock | $3,500 |

## Side activities
- **Taxi:** enter any taxi and press T. Pick up fares and drop them off; faster delivery pays more.
- **Runway Sprint:** a repeatable time trial at the airport that records your best time.
- **Property:** Bayview Tower penthouse ($5,000), with an elevator, a bed that saves the game and the best
  view in town.
- **Shops:** Threadline (outfits), Sunrise Diner and Taco Tide (healing), Coastline Sporting (ammo +
  armor), Sunfuel (quick repairs), Dex's Garage (repair, respray, which clears unseen heat, and engine
  upgrades), and Club Pulse (skip 2 hours at night).

## Systems summary
- **Heat:** crimes add heat only when witnessed (by people who survive their phone call) or seen by police.
  Stars at heat 1/3/6/10/16. Evade by breaking line of sight until the search times out (8 s + 5 s per star).
- **Consequences:** a hospital bill when you go down; legal fees and confiscated weapons when arrested.
- **Time:** one in-game minute per real second (24-minute day). Weather rolls every 4–10 game hours.

## Open-world activities (v0.4)
Genre ideas we implemented in our own way: shop hold-ups, armored-truck heists, skydiving, wildlife, a
city social feed and a cinematic camera.

- **Shop hold-ups:** aim at a clerk for 4 seconds and they drop $150–600. The clerk reports it (heat 3.5),
  and the shop can't be robbed again for 5 minutes.
- **Cash-in-transit trucks:** they appear downtown and on the Strip between 8:00 and 18:00. Below 52%
  health the vault doors open and 3 bags of $400–900 fall out (heat 4).
- **Skydiving:** above 18 m you are in free-fall; open the chute with Space or A. Landing without a chute
  from that height kills you.
- **Wildlife:** seagulls and pigeons flock and scatter at gunfire. Alligators guard marsh ponds and bite.
  Marsh ponds are shallow, so you wade through them and cars get bogged down.
- **Solmar Feed:** posts react to 3+ star chases, robberies, heists, parachute landings and property
  purchases.
