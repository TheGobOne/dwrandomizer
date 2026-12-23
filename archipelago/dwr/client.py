"""BizHawk client for DWR (works with the FCEUX connector too).

ROM side (common/archipelago.c in DWR, which has the full map):
  PRG $7FE0   "DWRAP", 3 version digits, pointer to the 32 byte UTF-8 slot name, custom music
              flag (1: with the wait loop, 2: frame music only, 3: a pack was given but left out),
              4 byte seed hash, herb cap << 4 | key cap
  $6820-21    items received so far (the client raises it after each item)
  $6822-25    chest bits, bit n = chest n
  $6826       search spot bits
  $682E       mailbox flag: 1 while a received item's message waits for the next step
  $6842-45    seed hash of the ROM that started this game (written by the ROM at a new game)
  $6846-4B    slot tags, 2 bytes each: seed hash bytes 0 and 1 of the ROM that last saved the slot
              (ROM version 003: byte 0 only)
  $6850       mailbox text in DW tiles, ended by $FA: a whole sentence of up to 38 characters
              (ROM version 005), or an item name of up to 16 that the ROM puts after "Thou hast found the"
"""
import logging
from typing import TYPE_CHECKING

from NetUtils import ClientStatus

import worlds._bizhawk as bizhawk
from worlds._bizhawk.client import BizHawkClient

from .data import BASE, GAME, GWAELIN, LOCATION_NAME_TO_ID, SLOT_FLAGS_OFF, SLOT_PROGRESSION_MARK
from .text import (LINE_LEN, TEXT_LEN, batch_line, cap_line, dropped_line, fold, full_line, includes_line,
                   received_line, received_text, replaced_line, waiting_line)

if TYPE_CHECKING:
    from worlds._bizhawk.context import BizHawkClientContext

logger = logging.getLogger("Client")

SIGNATURE = 0x7FE0
MAGIC = b"DWRAP"
SLOT_NAME_LEN = 32  # bytes of UTF-8 the ROM keeps for the slot name
# 002: no seed hash or carry caps; 003: 1-byte slot tags; 005: whole sentences in the found and mailbox messages
ROM_VERSIONS = (b"002", b"003", b"004", b"005")

AP_RECV = 0x6820
AP_BLOCK_SIZE = 7  # $6820-$6826
MAIL_FLAG = 0x682E  # 1 while a received item's message is waiting to be shown. Write exactly 1: the hook shifts it right, so 2 or $FF would be lost or shown on several steps
SEED_HASH = 0x6842  # 4 bytes: the seed hash of the ROM this game was started with
SLOT_TAGS = 0x6846  # 6 bytes: the tag of each save slot, 2 bytes each
SAVE_SLOT = 0x6039  # the save slot in use (0-2)
BATCH_AT = 4  # this many items waiting at once (a release, a reconnect) are given together, with one message
MAIL_TEXT = 0x6850  # the message text in DW tiles, ended by $FA: up to 38 characters from ROM version 005, 16 before

# DW's font order (common/dwr.c alphabet): a DW tile code is the index in this string.
DW_FONT = ("0123456789abcdefghijklmnopqrstuvwxyz"
           "ABCDEFGHIJKLMNOPQRSTUVWXYZ[]'*>_:=_.,-_?!;)(``/'___________ \n")


def slot_tag(seed_hash: bytes, size: int = 2) -> bytes:
    """The tag the ROM writes into a slot when it saves it (archipelago.c ap_slot_tag)."""
    if not seed_hash:
        return b""
    first = 0x5A if seed_hash[0] in (0, 0xFF) else seed_hash[0]
    return bytes([first, seed_hash[1]])[:size]


def untagged(tag: bytes) -> bool:
    """A slot no tagging ROM has saved: its first tag byte is 0 or $FF."""
    return not tag or tag[0] in (0, 0xFF)


def tiles(text: str) -> bytes:
    """Text as DW tiles, ended by $FA, for the mailbox."""
    if len(text) > LINE_LEN:
        raise ValueError(f"Mailbox text over {LINE_LEN} characters: {text!r}")
    return bytes([DW_FONT.index(c) if c in DW_FONT else DW_FONT.index(" ") for c in text] + [0xFA])


def dw_text(name: str, sender: str = "", player: int = 0, lines: bool = False, progression: bool = False) -> bytes:
    """The mailbox text for one item, as DW tiles. ROM version 005 and later (lines) show a whole sentence,
    "Heart Container from Alex."; older ROMs add "Thou hast found the" to "Herb from Alex"."""
    return tiles(received_line(name, sender, player, progression) if lines else received_text(name, sender, player))


def batch_tiles(count: int, sender: str = "", lines: bool = False, player: int = 0) -> bytes:
    """The mailbox text for a batch of 2 or more, as DW tiles: "5 items from Alex." on ROM version 005 and
    later, batch_text on older ROMs."""
    return tiles(batch_line(count, sender, player) if lines else batch_text(count, sender))


def batch_text(count: int, sender: str = "") -> str:
    """The mailbox text for a batch of 2 or more, shown as "Thou hast found the <text>.". The first option that fits
    the 16 character mailbox is used: "5 items from Al", "pile from Alex", "pile of 12 items", "12 items".
    Without a sender only the last two are used."""
    if sender:
        name = fold(sender) or "?"
        for text in (f"{count} items from {name}", f"pile from {name}"):
            if len(text) <= TEXT_LEN:
                return text
    text = f"pile of {count} items"
    return text if len(text) <= TEXT_LEN else f"{count} items"


X_POS = 0x3A        # the hero's tile on the map
Y_POS = 0x3B
MAP = 0x45          # 1 to MAP_LAST in a game; 0 at the title screen
MAP_LAST = 29       # Erdrick's Cave floor 2, the last map
GOLD = 0xBC         # 2 bytes
EQUIPMENT = 0xBE
KEYS = 0xBF
HERBS = 0xC0
INVENTORY = 0xC1    # 4 bytes, 2 items per byte
STATUS = 0xDF       # 0x01: carrying Gwaelin, 0x02: brought her back
STORY = 0xE4        # 0x04: Dragonlord defeated

# Inventory item numbers
INVENTORY_ITEMS = {
    "Torch": 0x1, "Fairy Water": 0x2, "Wings": 0x3, "Dragon's Scale": 0x4,
    "Fairy Flute": 0x5, "Fighter's Ring": 0x6, "Erdrick's Token": 0x7,
    "Silver Harp": 0xA, "Stones of Sunlight": 0xC, "Staff of Rain": 0xD,
}
QUEST = {0x5, 0x7, 0xA, 0xC, 0xD}
UNIQUE = QUEST | {0x4, 0x6}  # one of each in the pool: they wait for room instead of being dropped
# Named in the "Includes" window after a batch: the unique items and Erdrick's gear.
KEY_NAMES = {n for n, v in INVENTORY_ITEMS.items() if v in UNIQUE} | {"Erdrick's Sword", "Erdrick's Armor"}
# Given up to make room for a quest item, in this order. Not the Dragon's Scale or Fighter's Ring:
# there is one of each, and a worn one would leave its bonus behind.
REPLACEABLE = (0x1, 0x2, 0x3)


def opened_in_game(location: int, block: bytes) -> bool:
    """True when the location is one of this game's chests or search spots and its bit is set:
    the game then said "Thou hast found" itself. An item from !collect or a release is not."""
    n = location - BASE
    if 0 <= n < 31:
        return bool(int.from_bytes(block[2:6], "little") >> n & 1)
    if 0x40 <= n < 0x43:
        return bool(block[6] >> (n - 0x40) & 1)
    return False


class DWRClient(BizHawkClient):
    game = GAME
    system = "NES"
    patch_suffix = ".apdwr"  # the BizHawk Client opens .apdwr patches

    def __init__(self) -> None:
        super().__init__()
        self.slot_name = ""
        self.sig = b""            # the ROM signature last validated
        self.seed_hash = b""      # from the ROM signature; empty for ROMs made before it existed
        self.slot_tag = b""
        self.herb_cap = 6
        self.key_cap = 6
        self.music_noted = False
        self.stale_noted = False
        self.waiting_noted = -1   # the received index whose "no room" was logged
        self.ahead_noted = False
        self.last_received = -1   # the save's received count at the last poll, -1 before the first
        self.notes = []           # warnings from _effect, logged once its write succeeds
        self.say = []             # sentences from _effect for the game (ROM version 005 and later)
        self.extra_guards = []    # (addr, length) RAM bytes read by _effect that are not themselves written
        self.mail_queue = []      # mailbox texts still to show, one window per step
        self.off_noted = False    # the Random flags turned off were logged at connect
        self.mark = False         # the progression mark is on: progression items end in "!"
        self.lines = False        # ROM version 005 or later: the mailbox takes a whole sentence
        self.mail_sent = False    # a mailbox message was written and its flag not yet seen cleared
        self.mail_at = None       # (map, x, y) where the last message's window opened, until the hero leaves it

    async def validate_rom(self, ctx: "BizHawkClientContext") -> bool:
        try:
            sig = (await bizhawk.read(ctx.bizhawk_ctx, [(SIGNATURE, 16, "PRG ROM")]))[0]
            if sig[:5] != MAGIC:
                return False
            name_at = sig[8] | sig[9] << 8
            name = (await bizhawk.read(ctx.bizhawk_ctx, [(name_at, SLOT_NAME_LEN, "PRG ROM")]))[0]
        except bizhawk.RequestFailedError:
            return False
        sig = bytes(sig)
        if sig != self.sig:
            # Another ROM: its notes are new.
            self.sig = sig
            self.music_noted = False
            self.stale_noted = False
            self.waiting_noted = -1
            self.ahead_noted = False
            self.off_noted = False
            self.last_received = -1
            self.mail_sent = False
            self.mail_at = None
            self.mail_queue = []
            self.applied_sent = None
            if sig[5:8] not in ROM_VERSIONS:
                logger.warning("This ROM is DWR AP version %s, the client knows %s. Rebuild the ROM "
                               "from your .apdwr file, or update dwr.apworld.", sig[5:8].decode(errors="replace"),
                               ", ".join(v.decode() for v in ROM_VERSIONS))
        if sig[5:8] not in ROM_VERSIONS:
            return False  # another layout: reading it would send wrong checks
        self.slot_name = name.split(b"\x00")[0].decode("utf-8", errors="replace")
        if sig[10] and not self.music_noted:
            self.music_noted = True
            if sig[10] == 3:
                logger.warning("The custom music (a music pack or the theme music) did not fit in this ROM, so it plays the original music.")
            elif sig[10] == 2:
                logger.info("This ROM runs its custom music from the frame only, so busy frames can be slower.")
            else:
                logger.info("This ROM has custom music, which changes frame timing a little.")
        self.lines = sig[5:8] >= b"005"
        self.seed_hash = sig[11:15] if any(sig[11:15]) else b""
        self.slot_tag = slot_tag(self.seed_hash, 1 if sig[5:8] == b"003" else 2)
        caps = sig[15] if sig[5:8] != b"002" else 0
        self.herb_cap, self.key_cap = (caps >> 4, caps & 0x0F) if caps else (6, 6)
        ctx.game = self.game
        ctx.items_handling = 0b111  # receive everything, own items included
        ctx.want_slot_data = True  # for SLOT_FLAGS_OFF
        return True

    async def set_auth(self, ctx: "BizHawkClientContext") -> None:
        if self.slot_name:
            ctx.auth = self.slot_name

    async def game_watcher(self, ctx: "BizHawkClientContext") -> None:
        if ctx.server is None or ctx.slot is None:
            return
        self.note_flags_off(ctx)
        try:
            ram, block, mail, saved_hash, slot, tags = await bizhawk.read(ctx.bizhawk_ctx, [
                (0x0000, 0x100, "RAM"),
                (AP_RECV, AP_BLOCK_SIZE, "System Bus"),
                (MAIL_FLAG, 1, "System Bus"),
                (SEED_HASH, 4, "System Bus"),
                (SAVE_SLOT, 1, "System Bus"),
                (SLOT_TAGS, 6, "System Bus"),
            ])
        except bizhawk.RequestFailedError:
            return
        if not 1 <= ram[MAP] <= MAP_LAST:
            # RAM is 0 at the title screen, but for 1 frame after a power cycle it holds the emulator's fill
            # pattern (FF in the map, story and status bytes), which would read as Gwaelin rescued and the Dragonlord dead.
            self.mail_at = None  # a reset or the title screen: no window is open on the hero's tile
            self.mail_sent = False
            self.mail_queue = []
            self.waiting_noted = -1
            return  # title screen or menus: nothing in RAM is the game yet
        tag = bytes(tags[slot[0] * 2:slot[0] * 2 + len(self.slot_tag)]) if slot[0] < 3 else b""
        if not await self._check_seed(ctx, bytes(saved_hash), tag):
            return

        await self._send_checks(ctx, ram, block)
        await self._give_item(ctx, ram, block, mail[0])

    def note_flags_off(self, ctx) -> None:
        """Logs the Random flags generation turned off, once per ROM."""
        slot_data = getattr(ctx, "slot_data", None) or {}
        self.mark = bool(slot_data.get(SLOT_PROGRESSION_MARK))
        if not self.off_noted and slot_data.get(SLOT_FLAGS_OFF):
            self.off_noted = True
            logger.warning("These DWR flags were set to Random and are off, because Archipelago does not "
                           "support them: %s", ", ".join(slot_data[SLOT_FLAGS_OFF]))

    def tag_is_ours(self, tag: bytes) -> bool:
        """The slot was saved by this seed. A save from ROM version 003 has one tag byte, and
        its second byte is 0: that matches when the first byte does."""
        if tag == self.slot_tag:
            return True
        return len(self.slot_tag) == 2 and tag[:1] == self.slot_tag[:1] and tag[1:2] == b"\x00"

    async def _guarded_write(self, bizhawk_ctx, writes, guards) -> bool:
        try:
            return await bizhawk.guarded_write(bizhawk_ctx, writes, guards)
        except bizhawk.RequestFailedError:
            return False

    async def _check_seed(self, ctx, saved: bytes, tag: bytes) -> bool:
        """False when this game belongs to another seed: its chest bits would send wrong checks.

        The ROM writes its seed hash at a new game and tags a save slot each time it saves it.
        A save from before the hash has 0 or $FF there, and takes this ROM's hash."""
        if not self.seed_hash:
            return True  # a ROM from before the hash
        if saved in (b"\x00\x00\x00\x00", b"\xff\xff\xff\xff"):
            return await self._guarded_write(ctx.bizhawk_ctx, [(SEED_HASH, self.seed_hash, "System Bus")],
                                             [(SEED_HASH, saved, "System Bus")])
        if saved != self.seed_hash and self.tag_is_ours(tag):
            # This slot was saved by this ROM, but another seed started a game in another slot
            # since. The chest and search bits are that game's, so clear them and take the hash.
            # The ROM does this itself at Continue; this covers a save loaded some other way.
            # Return False either way: this poll's snapshot still holds the old bits.
            await self._guarded_write(
                ctx.bizhawk_ctx,
                [(SEED_HASH, self.seed_hash, "System Bus"), (AP_RECV + 2, bytes(5), "System Bus")],
                [(SEED_HASH, saved, "System Bus")])
            return False
        if saved != self.seed_hash or not (untagged(tag) or self.tag_is_ours(tag)):
            if not self.stale_noted:
                self.stale_noted = True
                logger.warning("This save was made with a different DWR seed. No checks or items are "
                               "sent for it. Start a New Game, or load the ROM this save belongs to.")
            return False
        self.stale_noted = False
        return True

    async def _send_checks(self, ctx, ram: bytes, block: bytes) -> None:
        found = set()
        chest_bits = int.from_bytes(block[2:6], "little")
        for n in range(31):
            if chest_bits >> n & 1:
                found.add(BASE + n)
        for n in range(3):
            if block[6] >> n & 1:
                found.add(BASE + 0x40 + n)
        if ram[STATUS] & 0x03:
            found.add(LOCATION_NAME_TO_ID[GWAELIN])
        new = found - ctx.checked_locations
        if new:
            await ctx.send_msgs([{"cmd": "LocationChecks", "locations": sorted(new)}])
        if not ctx.finished_game and ram[STORY] & 0x04:
            ctx.finished_game = True
            await ctx.send_msgs([{"cmd": "StatusUpdate", "status": ClientStatus.CLIENT_GOAL}])

    async def _publish_applied(self, ctx, applied: int) -> None:
        # The tracker reads this key: items the server sent minus items the save has received are waiting.
        key = (ctx.team, ctx.slot, applied)
        if getattr(self, "applied_sent", None) == key:
            return
        await ctx.send_msgs([{"cmd": "Set", "key": f"fceux_applied_{ctx.team}_{ctx.slot}", "default": 0,
                              "want_reply": False, "operations": [{"operation": "replace", "value": applied}]}])
        self.applied_sent = key

    async def _give_item(self, ctx, ram: bytes, block: bytes, mail_flag: int) -> None:
        received = block[0] | block[1] << 8
        if 0 <= received < self.last_received:
            # A New Game clears the count; loading another save can lower it.
            logger.info("The save's received count went from %d to %d (a New Game or another save), "
                        "so items from number %d on are given again.", self.last_received, received, received + 1)
            self.mail_sent = False
            self.mail_queue = []
            self.mail_at = None
            self.waiting_noted = -1
        self.last_received = received
        await self._publish_applied(ctx, received)
        if self._mail_busy(ram, mail_flag):
            return
        if self.mail_queue:
            # A second window for the last item (what happened to it), before the next item.
            ok = await self._guarded_write(
                ctx.bizhawk_ctx,
                [(MAIL_TEXT, self.mail_queue[0], "System Bus"), (MAIL_FLAG, b"\x01", "System Bus")],
                [(MAIL_FLAG, b"\x00", "System Bus"), (MAP, bytes([ram[MAP]]), "RAM")])
            if ok:
                self.mail_queue.pop(0)
                self.mail_sent = True
            return
        if received > len(ctx.items_received) and ctx.items_received and not self.ahead_noted:
            self.ahead_noted = True
            logger.warning("This save has received %d items, but the server has sent %d. It belongs to "
                           "another room or an older game: start a New Game for this room.",
                           received, len(ctx.items_received))
        if received >= len(ctx.items_received):
            return
        if len(ctx.items_received) - received >= BATCH_AT:
            await self._give_batch(ctx, ram, block, received)
            return
        item = ctx.items_received[received]
        name = ctx.item_names.lookup_in_game(item.item)
        self.notes = []
        self.say = []
        self.extra_guards = []
        self.shown = name   # what the game gives, when it is not the item itself
        writes = self._effect(name, ram)
        if writes is None:
            await self._note_waiting(ctx, ram, block, received, name)
            return
        nxt = received + 1
        given = bool(writes)
        writes.append((AP_RECV, bytes([nxt & 0xFF, nxt >> 8]), "System Bus"))
        # The game already said "Thou hast found" for your own opened chests and search spots.
        found_here = item.player == ctx.slot and opened_in_game(item.location, block)
        # Player 0 is the Archipelago server (starting items, !getitem), named "Archipelago" in the client
        # library. A release or !collect keeps the slot that found the item, so those name that player. "Server" is shorter, so it leaves room for the item name in the mailbox.
        sender = self._sender(ctx, item.player)
        from_other = item.player != ctx.slot
        msgs = []
        if self.lines:
            # The item as sent, then a window for what happened to it: lost, swapped, or gold.
            if given and not found_here:
                msgs.append(dw_text(name, sender if from_other else "", item.player, True, self._mark(item)))
            msgs += [tiles(line) for line in self.say]
        elif given and (not found_here or self.shown != name):
            # Older ROMs: the one text names what the game gave.
            msgs.append(dw_text(self.shown, sender if from_other else "", item.player, False, self._mark(item)))
        if msgs:
            writes.append((MAIL_TEXT, msgs[0], "System Bus"))
            writes.append((MAIL_FLAG, b"\x01", "System Bus"))
        # Only write if nothing changed since the snapshot: the counter (a save loaded, a reset),
        # MAP (a reset to title), MAIL_FLAG (no pending message), and every game byte the effect reads/writes.
        guards = self._build_guards(ram, block, writes)
        ok = await self._guarded_write(ctx.bizhawk_ctx, writes, guards)
        if ok and any(addr == MAIL_FLAG for addr, _data, _domain in writes):
            self.mail_sent = True
            self.mail_queue.extend(msgs[1:])
        if ok:
            for note in self.notes:
                logger.warning(note)
        if ok and given:
            logger.info("Received %s from %s.", name if self.shown == name else
                        f"{self.shown} (for {name})", sender)

    def _mail_busy(self, ram: bytes, mail_flag: int) -> bool:
        """True while the last mailbox message waits or is on screen: the next one must not be written yet.

        The ROM clears the flag when it opens the window, then prints the text from $6850 letter by letter,
        so text written while the window is open shows in it (the Torch's text in the Silver Harp's window).
        The hero cannot move while the window is open, so a step off the tile it opened on means it closed."""
        if mail_flag:
            return True
        here = (ram[MAP], ram[X_POS], ram[Y_POS])
        if self.mail_sent:
            self.mail_sent = False
            self.mail_at = here
            return True
        if self.mail_at is not None:
            if here == self.mail_at:
                return True
            self.mail_at = None
        return False

    async def _give_batch(self, ctx, ram: bytes, block: bytes, received: int) -> None:
        """Gives every waiting item at once and shows one message, "5 items from Alex".

        One mailbox window per item is 20 windows after a release. The items are applied one after
        another to a copy of the RAM, so the herb cap, the inventory slots and the gold add up the
        same as if they came one by one. The batch stops at an item that has to wait for room."""
        sim = bytearray(ram)
        final: dict = {}   # address -> last bytes written
        self.notes = []
        self.say = []
        self.extra_guards = []
        mentions = []      # (item, shown name, sender) of the items that get a mention in the message
        arrived = []       # (shown text, sender) of every item given, for the log
        given = 0
        n = received
        while n < len(ctx.items_received):
            item = ctx.items_received[n]
            name = ctx.item_names.lookup_in_game(item.item)
            self.shown = name
            writes = self._effect(name, sim)
            if writes is None:
                break
            for addr, data, _domain in writes:
                sim[addr:addr + len(data)] = data
                final[addr] = data
            if writes:
                given += 1
                sender = self._sender(ctx, item.player)
                arrived.append((name if self.shown == name else f"{self.shown} (for {name})", sender))
                found_here = item.player == ctx.slot and opened_in_game(item.location, block)
                if not found_here or (not self.lines and self.shown != name):
                    mentions.append((item, name if self.lines else self.shown, sender))
            n += 1
        if n == received:
            await self._note_waiting(ctx, ram, block, received,
                                     ctx.item_names.lookup_in_game(ctx.items_received[received].item))
            return
        writes = [(addr, data, "RAM") for addr, data in final.items()]
        writes.append((AP_RECV, bytes([n & 0xFF, n >> 8]), "System Bus"))
        msgs = []
        if len(mentions) == 1:
            # One item to mention: the same text the one-at-a-time path shows.
            item, shown, sender = mentions[0]
            from_other = item.player != ctx.slot
            msgs.append(dw_text(shown, sender if from_other else "", item.player, self.lines, self._mark(item)))
        elif mentions:
            sender = self._batch_sender(ctx, mentions)
            msgs.append(batch_tiles(len(mentions), sender, self.lines, mentions[0][0].player if sender else 0))
        if self.lines and len(mentions) > 1:
            # A batch hides which items came, so name the key items in a window of their own.
            keys = [shown for _item, shown, _sender in mentions if shown in KEY_NAMES]
            if keys:
                msgs.append(tiles(includes_line(keys)))
        if self.lines and self.say:
            # One more window for what was lost, swapped or turned to gold; the log has each one.
            msgs.append(tiles(self.say[0] if len(self.say) == 1 else full_line(len(self.say))))
        if msgs:
            writes.append((MAIL_TEXT, msgs[0], "System Bus"))
            writes.append((MAIL_FLAG, b"\x01", "System Bus"))
        guards = self._build_guards(ram, block, writes)
        ok = await self._guarded_write(ctx.bizhawk_ctx, writes, guards)
        if ok and any(addr == MAIL_FLAG for addr, _data, _domain in writes):
            self.mail_sent = True
            self.mail_queue.extend(msgs[1:])
        if ok:
            for note in self.notes:
                logger.warning(note)
            for text, sender in arrived:
                logger.info("Received %s from %s.", text, sender)
            logger.info("Received %d items at once (%d given).", n - received, given)

    def _build_guards(self, ram: bytes, block: bytes, writes: list) -> list:
        """Guards for an item write: AP_RECV, MAP, MAIL_FLAG when set, plus all RAM bytes written or relied on."""
        guards = [
            (AP_RECV, bytes(block[0:2]), "System Bus"),
            (MAP, bytes([ram[MAP]]), "RAM"),
        ]
        if any(addr == MAIL_FLAG for addr, _data, _domain in writes):
            guards.append((MAIL_FLAG, b"\x00", "System Bus"))
        seen_ram = {(MAP, 1)}
        for addr, data, domain in writes:
            if domain == "RAM" and (addr, len(data)) not in seen_ram:
                seen_ram.add((addr, len(data)))
                guards.append((addr, bytes(ram[addr:addr + len(data)]), "RAM"))
        for addr, length in self.extra_guards:
            if (addr, length) not in seen_ram:
                seen_ram.add((addr, length))
                guards.append((addr, bytes(ram[addr:addr + length]), "RAM"))
        return guards

    async def _note_waiting(self, ctx, ram: bytes, block: bytes, received: int, name: str) -> None:
        """Says once per item that it waits for room: in the log, and in the game from ROM version 005."""
        if self.waiting_noted == received:
            return
        if self.lines:
            ok = await self._guarded_write(
                ctx.bizhawk_ctx,
                [(MAIL_TEXT, tiles(waiting_line(name)), "System Bus"), (MAIL_FLAG, b"\x01", "System Bus")],
                [(AP_RECV, bytes(block[0:2]), "System Bus"),
                 (MAP, bytes([ram[MAP]]), "RAM"),
                 (MAIL_FLAG, b"\x00", "System Bus")])
            if not ok:
                return
            self.mail_sent = True
        self.waiting_noted = received
        logger.info("No room for %s yet. Make space in the inventory to receive it.", name)

    def _mark(self, item) -> bool:
        """True for a progression item when the progression mark is on (AP item flags bit 1)."""
        return self.mark and bool(getattr(item, "flags", 0) & 1)

    def _sender(self, ctx, player: int) -> str:
        """Who sent an item, as the message names them. Player 0 is the Archipelago server (starting items,
        !getitem), named "Archipelago" in the client library; "Server" is shorter, or "AP" when a player
        is called Server."""
        if player == 0:
            taken = any(fold(n).lower() == "server" for n in ctx.player_names.values())
            return "AP" if taken else "Server"
        return self._sender_label(ctx, player)

    @staticmethod
    def _sender_label(ctx, player: int) -> str:
        """The player's name, or "P<n>" when its first 15 letters match another player's: two names cut the same
        way would read the same in the message."""
        names = ctx.player_names
        name = names.get(player, "?")
        key = fold(name)[:15]
        if len(fold(name)) > 15 and any(other != player and fold(n)[:15] == key for other, n in names.items()):
            return f"P{player}"
        return name

    @staticmethod
    def _batch_sender(ctx, mentions) -> str:
        """The one other player all mentioned items came from, or "" (mixed senders, or your own items)."""
        players = {item.player for item, _shown, _sender in mentions}
        if len(players) == 1:
            only = players.pop()
            if only != ctx.slot:
                return mentions[0][2]
        return ""

    def _effect(self, name: str, ram: bytes):
        """RAM writes that give the item: [] when it is not given (dropped or already held),
        None when it has to wait for room (quest items, Dragon's Scale, Fighter's Ring)."""
        if name in ("Herb", "Magic Key"):
            addr, cap = (HERBS, self.herb_cap) if name == "Herb" else (KEYS, self.key_cap)
            if ram[addr] < cap:
                return [(addr, bytes([ram[addr] + 1]), "RAM")]
            self.extra_guards.append((addr, 1))
            self.notes.append(f"You already hold {cap} of {name}, the most this seed allows: "
                              "100 Gold instead.")
            self.say.append(cap_line(name))
            self.shown = name = "100 Gold"
        if name == "100 Gold":
            gold = min(ram[GOLD] | ram[GOLD + 1] << 8, 0xFFFF - 100) + 100
            return [(GOLD, gold.to_bytes(2, "little"), "RAM")]
        if name == "Erdrick's Sword":
            return [(EQUIPMENT, bytes([ram[EQUIPMENT] | 0xE0]), "RAM")]
        if name == "Erdrick's Armor":
            return [(EQUIPMENT, bytes([ram[EQUIPMENT] | 0x1C]), "RAM")]
        value = INVENTORY_ITEMS.get(name)
        if value is None:
            self.notes.append(f"{name} is not a DWR item this client knows, so it was skipped.")
            return []
        inv = bytearray(ram[INVENTORY:INVENTORY + 4])
        slots = [(i, shift) for i in range(4) for shift in (0, 4)]
        held = [(inv[i] >> shift) & 0xF for i, shift in slots]
        if value in UNIQUE and value in held:
            # No game message: loading an older save gives earlier items again, and most are held.
            self.extra_guards.append((INVENTORY, 4))
            self.notes.append(f"You already hold {name}, so it was skipped.")
            return []
        target = next((k for k, v in enumerate(held) if v == 0), None)
        if target is None and value in UNIQUE:
            for give_up in REPLACEABLE:
                if give_up in held:
                    target = held.index(give_up)
                    lost = next(n for n, v in INVENTORY_ITEMS.items() if v == give_up)
                    self.notes.append(f"The inventory is full: {name} replaces your {lost}.")
                    self.say.append(replaced_line(name, lost))
                    break
        if target is None:
            if value in UNIQUE:
                return None  # quest items, the Dragon's Scale and Fighter's Ring wait for room
            self.extra_guards.append((INVENTORY, 4))
            self.notes.append(f"Dropped {name}: the inventory is full.")
            self.say.append(dropped_line(name))
            return []
        i, shift = slots[target]
        inv[i] = (inv[i] & (0xF0 >> shift)) | (value << shift)
        return [(INVENTORY + i, bytes([inv[i]]), "RAM")]
