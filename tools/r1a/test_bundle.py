"""Private readback regressions. Mutations affect memory only, never the sealed bundle."""
import argparse
import copy
import json
from pathlib import Path
import tempfile

from bank import Bank, require
from convert import convert, sources
from verify import check_levels, check_rig


def reject(callback, signature):
    try:
        callback()
    except (KeyError, ValueError) as error:
        require(signature in str(error), f"unrelated error: {error}")
        print("rejected:", error)
        return
    raise AssertionError("accepted: "+signature)


def check_controls(root, lock, bundle):
    with Bank(bundle/"yard.r1a") as bank:
        check_rig(bank)
        check_levels(bank, None)
        for case in ("late", "duplicate", "offset", "missing", "dark", "anchor"):
            meta, arrays = copy.deepcopy(bank.meta), copy.deepcopy(bank.arrays)
            rig = bank.meta["rig"]
            if case == "late":
                rig["arc"]["476"] = rig["arc"]["475"]
                reject(lambda: check_rig(bank), "missing/late")
            elif case == "duplicate":
                rig["rig"][367].append(rig["arc"]["367"])
                reject(lambda: check_rig(bank), "duplicate arc")
            elif case == "offset":
                rig["arc"]["394"]["relative"][0] += 1
                reject(lambda: check_rig(bank), "torch moved")
            elif case == "missing":
                del bank.arrays["256/shell/Depth"]
                reject(lambda: check_levels(bank, None), "Depth")
            elif case == "dark":
                bank.arrays["256/local/Night/367/Weld/Lens.B"] = dict(shape=[256,256], zero=True, dtype="<f2")
                reject(lambda: check_levels(bank, None), "energy")
            else:
                bank.meta["views"][0]["anchor"][1] -= 1
                reject(lambda: check_levels(bank, None), "pivot")
            bank.meta, bank.arrays = meta, arrays
    folder, _, frozen, _ = sources(root, lock)
    if frozen["building"] in ("ConstructionYard-T71", "ConstructionYard-T01", "ConstructionYard-T04", "ConstructionYard-T06", "ConstructionYard-T10"):
        from rig import validated_proxy
        from convert import file_under
        roles = json.loads(file_under(folder,"Master/Relight/Index.json").read_text("utf-8-sig"))["roles"]
        proxy = file_under(folder,roles["blocker.Normal"]).read_bytes()
        table = file_under(folder,roles["channels"]).read_bytes()
        original = json.loads(table.decode("utf-8-sig"))["states"]["Normal"]
        version = frozen["building"]
        from bank import sha
        if sha(proxy) == original["sha256"]:
            require(validated_proxy(proxy,original,table,version) is original, "native binding")
        else:
            from calibration import proxy_size
            expected = proxy_size(version, sha(table), original["sha256"], sha(proxy))
            result = validated_proxy(proxy,original,table,version)
            require(result["sha256"] != original["sha256"] and len(result["nodes"])==expected,
                    "proxy exception no longer applicable")
            reject(lambda: validated_proxy(proxy[:-1],original,table,version), "unknown occlusion")
            reject(lambda: validated_proxy(proxy,original,table+b" ",version), "unknown occlusion")
            reject(lambda: validated_proxy(proxy,original,table,"ConstructionYard-T69"), "unknown occlusion")
            for field,value in (("name","foreign"), ("index",9), ("track","work")):
                wrong = copy.deepcopy(original)
                wrong["nodes"][0][field] = value
                reject(lambda: validated_proxy(proxy,wrong,table,version), "proxy correspondence")
    with tempfile.TemporaryDirectory() as temp:
        data = json.loads(lock.read_text("utf-8-sig"))
        data["buildings"][0]["inventory"] = "0"*64
        bad = Path(temp)/"wrong-lock.json"
        bad.write_text(json.dumps(data), encoding="utf8")
        reject(lambda: sources(root, bad), "inventory differs")
    reject(lambda: convert(root, lock, bundle), "new output directory")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("structures", type=Path)
    parser.add_argument("r0_lock", type=Path)
    parser.add_argument("bundle", type=Path)
    args = parser.parse_args()
    check_controls(args.structures.resolve(), args.r0_lock, args.bundle)
