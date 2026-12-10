// Stocks Tile -- the market ticker in GNOME's quick settings. Cairn's
// quick-settings-tile stone, turned around: Cairn's tile sent text TO the app;
// this one shows what the app knows.
//
// No network here. Stocks writes the ticker's markets to
// ~/.cache/stocks/ticker.json each time it paints its ticker (model/Snapshot);
// the tile watches that file and repaints. Closed Stocks -> the last numbers,
// with their age ("Updated 2 h ago").
//
//   the tile          title "Stocks", subtitle "Dow +0.42% · Nasdaq −0.31%"
//   click the tile    opens Stocks (or raises it)
//   the arrow         the menu: every market with price and change, the age,
//                     Open Stocks
//
// Opening goes through the desktop entry (Shell.App.activate), which D-Bus
// activates the app (install.sh writes the .service file).

import GObject from 'gi://GObject';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Shell from 'gi://Shell';
import St from 'gi://St';

import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';
import * as QuickSettings from 'resource:///org/gnome/shell/ui/quickSettings.js';

import {parseSnapshot, subtitle, ageText, dirClass} from './lib.js';

const APP_ID = 'io.github.scott8420.Stocks';
const APP_NAME = 'Stocks';
const ICON = `${APP_ID}-symbolic.svg`;   // copied in by install.sh

function snapshotFile() {
    return Gio.File.new_for_path(GLib.build_filenamev([GLib.get_user_cache_dir(), 'stocks', 'ticker.json']));
}

const StocksTileToggle = GObject.registerClass(
class StocksTileToggle extends QuickSettings.QuickMenuToggle {
    constructor(extension) {
        const gicon = Gio.icon_new_for_string(`${extension.path}/icons/${ICON}`);
        super({
            title: APP_NAME,
            subtitle: 'Open Stocks',
            gicon,
            toggleMode: false,
        });
        this._gicon = gicon;
        this._snap = null;
        this.menu.setHeader(gicon, APP_NAME, 'Markets');

        this._rows = new PopupMenu.PopupMenuSection();
        this.menu.addMenuItem(this._rows);

        this._note = new St.Label({text: '', style_class: 'stocks-tile-note', x_expand: true});
        const noteItem = new PopupMenu.PopupBaseMenuItem({reactive: false, can_focus: false});
        noteItem.add_child(this._note);
        this.menu.addMenuItem(noteItem);

        this.menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem());
        this.menu.addAction(`Open ${APP_NAME}`, () => this._openApp());

        // The tile's body opens the app; the arrow opens the menu.
        this.connect('clicked', () => this._openApp());

        // Watch the file; a rename over it (how Stocks writes) is a change.
        this._file = snapshotFile();
        try {
            this._monitor = this._file.monitor_file(Gio.FileMonitorFlags.WATCH_MOVES, null);
            this._monitor.connect('changed', () => this._load());
        } catch (e) {
            console.log(`stocks-tile: no file monitor -- ${e.message}`);
        }
        // The age goes stale on its own: repaint it every minute.
        this._ageId = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 60, () => {
            this._paintNote();
            return GLib.SOURCE_CONTINUE;
        });
        this._load();
    }

    _load() {
        this._file.load_contents_async(null, (file, res) => {
            let text = '';
            try {
                const [, bytes] = file.load_contents_finish(res);
                text = new TextDecoder().decode(bytes);
            } catch (e) {
                text = '';
            }
            this._snap = parseSnapshot(text);
            this._paint();
        });
    }

    _paint() {
        this.subtitle = subtitle(this._snap);
        this._rows.removeAll();
        if (this._snap && !this._snap.error) {
            for (const it of this._snap.items) {
                const item = new PopupMenu.PopupBaseMenuItem({style_class: 'stocks-tile-row'});
                item.add_child(new St.Label({text: it.label, style_class: 'stocks-tile-label', x_expand: true}));
                item.add_child(new St.Label({text: it.price, style_class: 'stocks-tile-price'}));
                item.add_child(new St.Label({
                    text: it.change || '—',
                    style_class: `stocks-tile-change ${dirClass(it.dir)}`,
                }));
                item.connect('activate', () => this._openApp());
                this._rows.addMenuItem(item);
            }
        }
        this._paintNote();
    }

    _paintNote() {
        if (!this._snap || this._snap.error) {
            this._note.text = this._snap?.error ?? '';
            return;
        }
        const age = ageText(this._snap.updated, Math.floor(Date.now() / 1000));
        this._note.text = this._snap.demo ? `${age} · demo quotes` : age;
    }

    _openApp() {
        Main.panel.closeQuickSettings?.();
        const app = Shell.AppSystem.get_default().lookup_app(`${APP_ID}.desktop`);
        if (app) {
            app.activate();   // starts it, or raises its window
            return;
        }
        // No desktop entry: ask D-Bus directly (the .service file starts it).
        Gio.DBus.session.call(APP_ID, `/${APP_ID.replaceAll('.', '/')}`, 'org.freedesktop.Application',
            'Activate', new GLib.Variant('(a{sv})', [{}]), null, Gio.DBusCallFlags.NONE, 30000, null,
            (conn, res) => {
                try {
                    conn.call_finish(res);
                } catch (e) {
                    console.log(`stocks-tile: could not open Stocks -- ${e.message}`);
                }
            });
    }

    destroy() {
        if (this._ageId) {
            GLib.source_remove(this._ageId);
            this._ageId = 0;
        }
        this._monitor?.cancel();
        this._monitor = null;
        super.destroy();
    }
});

const StocksTileIndicator = GObject.registerClass(
class StocksTileIndicator extends QuickSettings.SystemIndicator {
    constructor(extension) {
        super();
        this.quickSettingsItems.push(new StocksTileToggle(extension));
    }

    destroy() {
        this.quickSettingsItems.forEach(item => item.destroy());
        super.destroy();
    }
});

export default class StocksTileExtension extends Extension {
    enable() {
        this._indicator = new StocksTileIndicator(this);
        Main.panel.statusArea.quickSettings.addExternalIndicator(this._indicator);
    }

    disable() {
        this._indicator?.destroy();
        this._indicator = null;
    }
}
