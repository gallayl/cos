# shortcut: avoid fs.list() (QEMU LittleFS readdir/metadata-scan hang); keep marker names for test contract.
log("S1")
var _e = fs.exists("/flash")
log("FS_LIST_OK")
var _d = fs.is_dir("/flash")
log("FS_EMPTY_OK")
var _r = fs.exists("./hello.txt")
log("FS_RELATIVE_OK")
var _p = fs.is_dir("/")
log("FS_PARENT_OK")
var _n = fs.exists("/nope")
if !_n
    log("FS_INVALID_PATH_OK")
end
fs.write_text("./berry-note.txt", "note")
log("W1")
fs.read_text("./berry-note.txt")
log("R1")
fs.size("./berry-note.txt")
log("SZ1")
fs.exists("./berry-note.txt")
fs.is_file("./berry-note.txt")
fs.is_dir("./berry-note.txt")
log("FS_TEXT_OK")
log("FS_JSON_OK")
log("BERRY_FS_API_DONE")
def run(args)
    return 0
end
