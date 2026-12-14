# Sensor mounting

Reference aid only — not ADAS/ACC. Shoulder check still required.

## Positions (top view)

```
                 FRONT
        ┌─────────────────────┐
        │      TF02-Pro       │  front bumper / grille, centre,
        │         ▲           │  pointing straight ahead
        │                     │
        │       cabin         │
        │                     │
        └─────────────────────┘
   TFmini Plus             TFmini Plus
   LEFT corner             RIGHT corner
        ╲   LD2451 centre   ╱   behind rear bumper cover,
         ╲      ▼          ╱    upright, pins up
   blind-spot car    blind-spot car
                 REAR
```

## TFmini Plus (blind spot, ×2)

- One on each **rear bumper corner**, where the bumper wraps from the back
  face to the side face.
- Aim **~30–45° back-and-out** from the car's centreline, level (no
  up/down tilt). Straight back duplicates the LD2451; straight sideways
  misses cars approaching from behind.
- Height **40–55 cm** off the ground, roughly level with factory rear
  parking sensors.
- **The lens must be exposed.** TFmini Plus is LiDAR (infrared light) —
  it cannot see through bumper plastic. Do not mount it behind the
  bumper cover. (The LD2451 radar can go inside; 24 GHz passes plastic.)
- Hidden options: flush-mount through a small cut window in the bumper
  (like factory parking sensors, seal with silicone), tuck under the
  lower bumper lip with the lens peeking below the cover line, or use an
  existing reflector/vent opening if the lens view is unobstructed.
- Keep clear of the exhaust tip (heat/soot), tow-hook cover, and
  parking sensors. Drip loop in the cable before the connector;
  connector facing down/back.
- Wiring: behind the bumper cover, through the existing rubber grommet
  near the tail light (follow the parking-sensor harness path) into the
  trunk to the rear ESP32-S3 node. Stranded Cat5 works for the run:
  5V/GND on paralleled pairs, TX/RX each twisted with ground.

## LD2451 (rear approach warning, ×1)

- Rear centre, **inside** the bumper cover is fine (radar passes
  plastic; no metal in front of it).
- Upright, pin header on top, slight downward tilt.
- Bare board is not waterproof: sealed box or dry bumper interior.

## TF02-Pro (front distance, ×1)

- Front bumper/grille centre, lens exposed, pointing straight ahead,
  level. Only the sensor cable crosses the firewall; the front ESP32-C3
  node lives inside the cabin near the fuse box.

## Aim check before final mounting

Tape the sensors on temporarily first. Park a car (or stand a person) in
each blind spot and confirm the dashboard shows ~1–3 m and goes red.
Adjust angle until it triggers where you want and does not false-trigger
on guardrails or parked cars when driving past. Cut/drill only after the
angle is proven.

Winter note: road-salt film on the lens shortens range — wipe it when
you clean the rear camera.
