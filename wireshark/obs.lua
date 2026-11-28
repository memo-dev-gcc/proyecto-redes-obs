-- obs.lua
-- Para que Wireshark muestre los campos de nuestro protocolo.
-- Copiar en la carpeta de plugins de Wireshark:
--   Windows: %APPDATA%\Wireshark\plugins
--   Linux:   ~/.local/lib/wireshark/plugins
-- y en el filtro escribir: obs

obs = Proto("obs", "Protocolo OBS")

tipos = {"SYN", "SYN_ACK", "ACK", "MENSAJE", "ARCHIVO_INFO", "ARCHIVO_DATOS", "FIN"}

f_tipo = ProtoField.uint8("obs.tipo", "Tipo", base.DEC, tipos)
f_sec  = ProtoField.uint32("obs.secuencia", "Secuencia")
f_long = ProtoField.uint16("obs.longitud", "Longitud")
f_crc  = ProtoField.uint32("obs.crc", "CRC-32", base.HEX)
obs.fields = {f_tipo, f_sec, f_long, f_crc}

function obs.dissector(buf, pinfo, arbol)
    if buf:len() < 14 or buf(0, 2):string() ~= "OB" then
        return 0
    end
    pinfo.cols.protocol = "OBS"
    pinfo.cols.info = (tipos[buf(3, 1):uint()] or "?") .. "  sec=" .. buf(4, 4):uint()

    local t = arbol:add(obs, buf(), "Protocolo OBS")
    t:add(buf(0, 2), "Magia: OB")
    t:add(buf(2, 1), "Version: " .. buf(2, 1):uint())
    t:add(f_tipo, buf(3, 1))
    t:add(f_sec,  buf(4, 4))
    t:add(f_long, buf(8, 2))
    t:add(f_crc,  buf(10, 4))
    if buf:len() > 14 then
        t:add(buf(14), "Datos (" .. (buf:len() - 14) .. " bytes)")
    end
end

DissectorTable.get("udp.port"):add(5050, obs)
