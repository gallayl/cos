var __cos_mod_1 = cos_import("@cos/fs")
var fs = __cos_mod_1.find("default")
class Mkdir
    def run(args)
        var path = "/flash/mkdir_demo"
        if size(args) > 0
            path = args[0]
        end
        var created = fs.mkdir(path)
        if created != true
            print(str(created))
            return 1
        end
        print("created " + path)
        var removed = fs.remove(path)
        if removed != true
            print(str(removed))
            return 1
        end
        print("removed " + path)
        return 0
    end
end

var __cos_entry = Mkdir()
