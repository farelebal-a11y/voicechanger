script_name('VoiceChanger')

local ffi = require 'ffi'
local hook = require 'monethook'

ffi.cdef[[
typedef void (*DSPPROC)(uint32_t, uint32_t, void*, uint32_t, void*);
uint32_t BASS_RecordStart(uint32_t freq, uint32_t chans, uint32_t flags, void* proc, void* user);
uint32_t BASS_ChannelSetDSP(uint32_t handle, DSPPROC proc, void* user, int priority);
void vc_set(int on, float semitone, float robot_hz, float gain);
void vc_dsp(uint32_t, uint32_t, void*, uint32_t, void*);
int vc_calls(void);
]]

local bass, vc, rec
local preset = { -- nama = {semitone, robot_hz}
    cewek = {5, 0}, cowok = {-4, 0}, anak = {8, 0},
    monster = {-8, 0}, robot = {0, 60},
    borak = {-5, 30}, bocah = {8, 0}
}

local function chat(t) sampAddChatMessage('[VC] ' .. t, -1) end

-- .so tidak bisa di-load dari sdcard, jadi disalin ke folder privat game
local function loadLib()
    local pkg = io.open('/proc/self/cmdline', 'rb'):read('*a'):match('^[^%z:]+')
    local name = ffi.arch == 'arm64' and 'libvc64.so' or 'libvc32.so'
    local src = assert(io.open(getWorkingDirectory() .. '/' .. name, 'rb'), name .. ' tidak ada')
    local path = '/data/data/' .. pkg .. '/' .. name
    local dst = assert(io.open(path, 'wb'))
    dst:write(src:read('*a'))
    src:close(); dst:close()
    return ffi.load(path)
end

function main()
    while not isSampAvailable() do wait(100) end

    local ok, err = pcall(function()
        vc = loadLib()
        bass = ffi.load('bass')
        rec = hook.new('uint32_t(*)(uint32_t, uint32_t, uint32_t, void*, void*)',
            function(freq, chans, flags, proc, user)
                local h = rec.call(freq, chans, flags, proc, user)
                if h ~= 0 then
                    -- DSP-nya fungsi C, jadi Lua tidak jalan di thread audio
                    bass.BASS_ChannelSetDSP(h, vc.vc_dsp, nil, 0)
                end
                return h
            end,
            ffi.cast('uintptr_t', bass.BASS_RecordStart))
    end)
    if not ok then print(err); chat('Gagal: ' .. tostring(err)); return end

    sampRegisterChatCommand('vc', function(arg)
        arg = arg:lower()
        local p = preset[arg]
        if p then
            vc.vc_set(1, p[1], p[2], 1.0); chat('Suara: ' .. arg)
        elseif arg == 'off' then
            vc.vc_set(0, 0, 0, 1.0); chat('Mati')
        elseif arg == 'cek' then
            chat('DSP ca
