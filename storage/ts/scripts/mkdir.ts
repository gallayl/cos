import fs from "@cos/fs";

export default class Mkdir implements CosApplication {
  run(args: string[]): number {
    let path = "/flash/mkdir_demo";
    if (args.length > 0) {
      path = args[0];
    }
    const created = fs.mkdir(path);
    if (created !== true) {
      print(str(created));
      return 1;
    }
    print("created " + path);

    const removed = fs.remove(path);
    if (removed !== true) {
      print(str(removed));
      return 1;
    }
    print("removed " + path);
    return 0;
  }
}
