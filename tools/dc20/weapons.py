"""The book's ten rules about Weapons, said once: the intro above the cards of the Weapons category. The book says the Weapon Styles and
Properties twice (on their own, then again in the three steps to customize a Weapon): each is here once."""

# the rules of the book it takes the place of (its table of examples is left out: each name in it is a card)
REPLACED = ["Weapons", "Weapon Types", "Weapon Styles", "Weapon Properties", "Weapon Examples", "Customized Weapons",
            "Step 1: Weapon Types", "Step 2: Weapon Style & Damage", "Step 3: Weapon Properties", "Reskinning Weapons"]


def _section(name: str, *body: str) -> dict:
    return {"name": name, "body": "\n".join(body)}


def intro() -> dict:
    return {"body": "\n".join([
        "Every Weapon has a Type (Melee or Ranged), a Style (Axe, Sword, Hammer, etc.) and Properties.",
        "• Melee Weapons use your Melee Range (see [[Melee Attack|Attack Ranges]]).",
        "• Ranged Weapons have a Range of 15/45, or 30/90 if Long-Ranged (see [[Ranged Attack|Attack Ranges]]).",
        "• Attacking takes 1 hand, or 2 if the Weapon is Two-Handed.",
        "• Throwing a Weapon without Toss or Thrown makes it an Improvised Weapon for that Attack (see [[Throwing Melee "
        "Weapons|Throwing]]).",
    ]), "sections": [
        _section("Weapon Styles",
                 "With Weapon Training, when you Attack you can spend 1 AP or 1 SP to use the Style’s Weapon Enhancement. You can "
                 "change a Style’s damage type to Bludgeoning, Piercing or Slashing.",
                 "Melee:",
                 "• Axe (Slashing). Bleed: the target makes a Repeated Physical Save or begins Bleeding.",
                 "• Fist (Bludgeoning, Piercing or Slashing). Grapple: Physical Save or it is Grappled by you. Fist Weapons count as a "
                 "free hand for Grappling.",
                 "• Hammer (Bludgeoning). Knockback: Might Save or it is pushed 1 Space, 1 more each time you use this.",
                 "• Pick (Piercing). Hinder: Agility Save or it is Hindered until the end of its next turn.",
                 "• Spear (Piercing). Slow: Agility Save or it is Slowed until the end of its next turn.",
                 "• Staff (Bludgeoning). Trip: Physical Save or it falls Prone.",
                 "• Sword (Slashing). Accuracy: add a d4 Help Die to your Attack Check.",
                 "• Whip (Slashing). Pull: Might Save or it is moved 1 Space horizontally toward you, left or right, 1 more each time "
                 "you use this.",
                 "Ranged:",
                 "• Bow (Piercing). Slow: Agility Save or it is Slowed until the end of its next turn.",
                 "• Crossbow (Piercing). Accuracy: add a d4 Help Die to your Attack Check.",
                 "• Sling (Bludgeoning). Hinder: Agility Save or it is Hindered until the end of its next turn."),
        _section("Customized Weapons",
                 "At Character Creation (or crafting one later):",
                 "• Choose Melee or Ranged. It deals 1 damage; a Ranged Weapon also gets Ammo and Two-Handed for free.",
                 "• Choose its Style and damage type.",
                 "• Give it 2 points of Properties, none more than once, meeting any requirement first. A Ranged Weapon can spend 1 "
                 "to remove Two-Handed."),
        _section("Melee Properties",
                 "The cost in points is in parentheses; the book gives none for Toss and Thrown.",
                 "• (1) Concealable: drawing it doesn’t provoke Opportunity Attacks. Drawn as part of an Attack, you have ADV on it, "
                 "once against each creature per Combat.",
                 "• (1) Guard: +1 PD while wielding it.",
                 "• (2) Heavy: +1 damage. Requires Two-Handed.",
                 "• (1) Impact: +1 damage on Heavy Hits.",
                 "• (1) Multi-Faceted: a second Weapon Style. An Attack can use both Enhancements, and you choose which Style’s damage "
                 "type it deals (a Halberd, Axe and Pick: Slashing or Piercing, with Bleed, Hinder or both).",
                 "• (1) Reach: +1 Space of Melee Range when you Attack with it.",
                 "• (1) Returning: it returns to your hand when you Miss a Ranged Attack. Requires Toss. DC Tip: on a Hit it falls to "
                 "the ground.",
                 "• (1) Silent: Ranged Attacks with it while Hidden don’t reveal your position.",
                 "• Toss: throw it as a Ranged Martial Attack (5/10: normal up to 5 Spaces, DisADV up to 10). Thrown farther, it is an "
                 "Improvised Weapon (see [[Throwing]]).",
                 "• Thrown: as Toss, with a range of 10/20.",
                 "• (-1) Two-Handed: takes 2 hands to Attack. Not with Versatile.",
                 "• (-1) Unwieldy: DisADV on Attacks against targets within 1 Space of you.",
                 "• (1) Versatile: wield with 1 or 2 hands; with 2, +2 to Hit. Not with Two-Handed."),
        _section("Ranged Properties",
                 "• Ammo (free): needs ammunition; you can load it as part of an Attack.",
                 "• (2) Heavy: +1 damage. Requires Two-Handed and Weapon Mastery.",
                 "• (1) Deft: no DisADV on Ranged Attacks from being Prone.",
                 "• (1) Impact: +1 damage on Heavy Hits.",
                 "• (1) Long-Ranged: Range 30/90.",
                 "• (1) Multi-Faceted: as for Melee Weapons.",
                 "• (1) Silent: when you make a Ranged Attack while Hidden, you stay Unheard. (To stay Hidden you must be Unseen too.)",
                 "• (-1) Cumbersome: 1 AP to draw, stow or pick it up.",
                 "• (-1) Reload: +1 damage, but reloading takes 1 AP or 1 SP and a free hand, and must be done again if you stop "
                 "holding it. DC Tip: with a misfire mechanic, loaded Weapons risk misfiring while stowed."),
        _section("Reskinning",
                 "With your GM’s approval a Weapon can look like anything: its look is just flavor, and similar-looking Weapons needn’t "
                 "work alike. A sword may use the Axe Style (a serrated edge, say), and so may a Ranged Weapon."),
        _section("Without Training", "You can’t use the Enhancement of a Weapon you lack Training with."),
    ]}
