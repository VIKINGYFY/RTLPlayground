const fieldLabels = {
    en: {
        presence: "Module presence", inserted: "Inserted", empty: "Empty slot",
        type: "Transceiver type", connector: "Connector", compliance: "Ethernet compliance",
        medium: "Medium (A0h)", wavelength: "Wavelength (A0h)", rate: "Nominal signaling rate",
        oui: "Vendor OUI", vendor: "Vendor", model: "Part number", revision: "Revision",
        serial: "Serial number", date: "Date code",
        reading: "Reading SFP modules…", unreadable: "Module information could not be read.",
        passive: "Passive copper cable", active: "Active copper cable", optical: "Optical fiber",
        twistedPair: "Copper twisted pair", outOfBand: "Outside stated band"
    },
    zh: {
        presence: "模块状态", inserted: "已插入", empty: "未插入",
        type: "收发器类型", connector: "连接器", compliance: "以太网合规代码",
        medium: "传输介质 (A0h)", wavelength: "波长 (A0h)", rate: "标称信号速率",
        oui: "供应商 OUI", vendor: "供应商名称", model: "模块型号", revision: "模块修订",
        serial: "序列号", date: "日期代码",
        reading: "正在读取 SFP 模块…", unreadable: "无法读取模块信息。",
        passive: "无源铜缆", active: "有源铜缆", optical: "光纤",
        twistedPair: "铜双绞线", outOfBand: "超出声明波段"
    }
};

const label = {...fieldLabels[rtlLang], link: t("c_link"), eeprom: "EEPROM", ...sfpDiagnosticLabels};
const order = [
    "presence", "link", "type", "connector", "compliance", "medium", "wavelength", "rate",
    "vendor", "oui", "model", "revision", "serial", "date", "eeprom",
    ...Object.keys(sfpDiagnosticLabels)
];

const connectorTypes = {
    1: "SC", 7: "LC", 8: "MT-RJ", 9: "MU", 11: "Optical pigtail",
    12: "MPO 1×12", 33: "Copper pigtail", 34: "RJ45", 35: "Fixed connector"
};
// A0h byte, mask, Ethernet code and applicable transmitter wavelength range in nm.
const ethernetCodes = [
    [3, 0x80, "10GBASE-ER", 1530, 1565], [3, 0x40, "10GBASE-LRM", 1260, 1355],
    [3, 0x20, "10GBASE-LR", 1260, 1355], [3, 0x10, "10GBASE-SR", 840, 860],
    [6, 0x08, "1000BASE-T"], [6, 0x04, "1000BASE-CX"],
    [6, 0x02, "1000BASE-LX", 1270, 1355], [6, 0x01, "1000BASE-SX", 770, 860]
];

function moduleFields(hex) {
    if (typeof hex !== "string" || !/^[0-9a-f]{192}$/i.test(hex)) return;
    // Only retry incomplete reads. A different identifier uses another layout.
    if (!hex.startsWith("03")) return null;
    const data = hex.match(/../g).map(byte => parseInt(byte, 16));
    const ascii = (offset, length) => data.slice(offset, offset + length)
        .map(byte => byte >= 32 && byte <= 126 ? String.fromCharCode(byte) : " ").join("").trim();
    const codes = ethernetCodes.filter(([offset, bit]) => data[offset] & bit);
    const compliance = codes.map(([, , standard]) => standard);
    if ((data[3] & 1) && data[36]) compliance.push("0x" + hex.slice(72, 74).toUpperCase());
    const connectorCode = data[2];
    const connector = connectorCode && (connectorTypes[connectorCode] || "0x" + hex.slice(4, 6).toUpperCase());
    const copper = data[8] & 0x0c;
    const wavelength = data[60] * 256 + data[61];
    const rate = data[12] === 255 ? data[66] * 250 : data[12] * 100;
    const oui = data.slice(37, 40).some(Boolean) && hex.slice(74, 80).match(/../g).join(":").toUpperCase();
    // A0h byte 9 can identify twisted pair even when the connector code is ambiguous.
    const twistedPair = connectorCode === 34 ||
        (data[9] === 0x40 && !copper && !wavelength && !data[3] && !data[6] && !data[36]);
    const optical = !twistedPair && !copper && wavelength && wavelength !== 65535 && ![33, 35].includes(connectorCode);
    const medium = twistedPair ? label.twistedPair : copper & 4 ? label.passive : copper & 8 ? label.active :
        optical ? label.optical : "";
    // Report contradictions without changing the medium or substituting a guessed wavelength.
    let wave = optical && wavelength + " nm";
    const [, , , min, max] = codes[0] || [];
    if (wave && compliance.length === 1 && min && (wavelength < min || wavelength > max))
        wave = "0x" + hex.slice(120, 124).toUpperCase() + " (" + label.outOfBand + ")";
    return {
        vendor: ascii(20, 16), model: ascii(40, 16), type: "SFP/SFP+/SFP28",
        rate: rate && rate + " MBd", compliance: compliance.join(", "),
        connector, medium, wavelength: wave, revision: ascii(56, 4),
        serial: ascii(68, 16), date: ascii(84, 8), oui
    };
}

const slots = {};
const table = $("sfp-table");
const status = $("sfp-status");
let tableLayout;

function renderModuleTable(ports) {
    const columns = ports.map(p => {
        if (!p.enabled) return {presence: label.empty, link: "–"};
        const fields = slots[p.port]?.fields || {
            vendor: p.sfp_vendor, model: p.sfp_model, serial: p.sfp_serial, eeprom: label.unreadable
        };
        return {presence: label.inserted, link: linkText(p, true), ...fields, ...sfpDiagnostics(p)};
    });
    const rows = order.filter(key => columns.some(column => column[key] != null));
    const layout = ports.map(p => p.port).join() + ":" + rows.join();
    if (tableLayout !== layout) {
        const heading = h("tr", null, [
            h("th", {scope: "col", text: t("c_field")}),
            ...ports.map(p => h("th", {scope: "col", text: t("c_port") + " " + portNumber(p)}))
        ]);
        const body = rows.map(key => h("tr", null, [
            h("th", {scope: "row", text: label[key]}),
            ...ports.map(() => h("td"))
        ]));
        table.replaceChildren(h("thead", null, [heading]), h("tbody", null, body));
        tableLayout = layout;
    }
    const body = table.tBodies[0].rows;
    rows.forEach((key, i) => {
        const cells = body[i].cells;
        columns.forEach((column, j) => {
            const cell = cells[j + 1];
            const value = column[key] || "–";
            if (key === "link") setLinkSpeed(cell, ports[j]);
            if (cell.textContent !== value) cell.textContent = value;
        });
    });
}

export async function refresh() {
    const snapshot = S.ports;
    const ports = snapshot.filter(p => p.isSFP);
    const pending = [];
    const now = performance.now();
    for (const p of ports) {
        if (!p.enabled || p.sfp_options == null) {
            delete slots[p.port];
            continue;
        }
        // A host rate change can replace A0h without a presence edge.
        const key = JSON.stringify([p.sfp_vendor, p.sfp_model, p.sfp_serial, p.sfp_options, p.link]);
        let slot = slots[p.port];
        if (slot?.key !== key) slot = slots[p.port] = {port: p.port, key, retry: 0};
        if (slot.fields === undefined && now >= slot.retry) {
            slot.retry = now + 15000;
            pending.push(slot);
        }
    }
    if (pending.length) {
        status.textContent = label.reading;
        try {
            const data = await getJSON("/sfp.json");
            // A replaced slot no longer points at the object held by this read.
            for (const slot of pending) slot.fields = moduleFields(data?.[slot.port]);
        } catch (error) {
            // The next eligible port poll retries a failed read.
        } finally {
            status.textContent = "";
        }
    }
    if (curTab === "ports" && snapshot === S.ports) renderModuleTable(ports);
}
