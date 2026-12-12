set -eu
.venv/bin/python -u - <<'PY'
from pathlib import Path
import hashlib,json,subprocess,shutil,tarfile
def sha(p):
    with Path(p).open("rb") as f: return hashlib.file_digest(f,"sha256").hexdigest()
root=Path.cwd()
base="81cf25415bd0c06944dce78d0bb80c9bcf7860ef"
published="a4186e1f4a23f920bcf4d72af4c6e39b1bbc23b2"
prep=root/"build/bloomml-c4-software-slice-publication-20261212-v1"
index=prep/"publication_scope.json"; post=prep/"post_format_scope.json"; receipt=prep/"publication_receipt.json"
assert sha(index)=="a13adda8c60b9dfcb3ba02d01e341196be5f7c5b396edd74ac0172dd121af754"
assert sha(post)=="9d3d422d5df877cb03b82b7d00fd8b688a16e446eb52ecf6a2e8bffbcad25ef4"
assert sha(receipt)=="0ebf9dc1f843be7a020c5384b0211eaa0f10ebbf02d28539f71decec67c789ef"
m=json.loads(index.read_text()); f=json.loads(post.read_text()); c=json.loads(receipt.read_text())
ux=m["ux"]; scope=set(m["paths"]); hashes=m["before_format_sha256"]; wt=Path(m["worktree"])
assert len(ux)==78 and len(scope)==9 and not scope&set(ux)
assert m["base"]==f["base"]==base and f["head"]==c["head"]==published and set(f["paths"])==scope==set(hashes)==set(f["source_sha256"])
def git(*a,cwd=root): return subprocess.check_output(["git",*a],cwd=cwd,text=True).strip()
def dirty():
    es=[e for e in subprocess.check_output(["git","status","--porcelain=v1","-z","--untracked-files=all"],cwd=root).split(b"\0") if e]
    assert all(e[:2] in (b" M",b"??") for e in es),"Unexpected staging/conflict/delete"
    return {e[3:].decode():e[:2].decode() for e in es}
def verify_ux(): assert all(Path(p).is_file() and not Path(p).is_symlink() and sha(p)==h for p,h in ux.items()),"UX mismatch"
verify_ux()
assert git("rev-parse","HEAD",cwd=wt)==published
assert not git("status","--porcelain","--untracked-files=all",cwd=wt)
assert git("ls-remote","--heads","origin","refs/heads/main").split()[0]==published
assert git("rev-parse",published+"^")==base
assert set(git("diff","--name-only",base,published).splitlines())==scope
assert all(sha(wt/p)==h for p,h in f["source_sha256"].items())
report=wt/c["report_path"]
assert sha(report)==c["report_sha256"]=="38d9fda8949069e273c9c5e4b49560d50791525d52c4fcadac28c1d998cd8ade"
q=json.loads(report.read_text())
assert q["decision"]=="PASS" and q["source"]==q["source_after"] and not q["source"]["dirty"] and q["source"]["sha"]==published
assert len(q["stages"])==16 and all(r["status"]=="PASS" for r in q["stages"].values())
for k,v in q["stages"].items():
    assert sha(report.parent/v["log"])==v["log_sha256"],k
    if "junit_sha256" in v: assert sha(report.parent/(k+".xml"))==v["junit_sha256"],k
assert sha(prep/"c4-exact-lab.xml")==c["exact_lab_sha256"] and sha(prep/"c4-exact-lab.log")==c["exact_lab_log_sha256"]
archive="reports/ml/c3d_offline_20261212/research_recovery.tar.gz"
assert sha(archive)==sha(wt/archive)==m["archive_sha256"]
head=git("rev-parse","HEAD")
branch=git("branch","--show-current")
assert branch=="agent-work" and head in (base,published)
before=dirty()
out=root/"build/bloomml-c4-software-reconcile-20261212-v1"
out.mkdir(exist_ok=False)
if head==base:
    assert set(before)==set(ux)|scope
    assert all(sha(p)==h and Path(p).is_file() and not Path(p).is_symlink() for p,h in hashes.items())
    saved=out/"original"
    for p in sorted(scope):
        target=saved/p
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(p,target)
        assert sha(target)==hashes[p]
    bundle=out/"pre_sync_c4_sources.tar.gz"
    with tarfile.open(bundle,"w:gz") as t:
        for p in sorted(scope): t.add(saved/p,arcname=p,recursive=False)
    with tarfile.open(bundle) as t:
        assert set(t.getnames())==scope
        for p in scope: assert hashlib.sha256(t.extractfile(p).read()).hexdigest()==hashes[p]
    (out/"pre_sync.json").write_text(json.dumps({"head":head,"scope_sha256":hashes,"ux_sha256":ux,"backup_sha256":sha(bundle)},indent=2,sort_keys=True)+"\n")
    print("C4_RECONCILE_BACKUP_PASS",json.dumps({"paths":9,"sha256":sha(bundle)}),flush=True)
    subprocess.run(["git","fetch","origin","main"],check=True)
    assert git("rev-parse","origin/main")==published
    try:
        # Only the nine backed-up, already published paths. Never reset/stash/clean.
        for p in sorted(scope):
            assert sha(p)==hashes[p] and before[p]==" M"
            Path(p).write_bytes(subprocess.check_output(["git","show",base+":"+p]))
        assert set(dirty())==set(ux)
        verify_ux()
        subprocess.run(["git","merge","--ff-only",published],check=True)
    except BaseException:
        if git("rev-parse","HEAD")==base:
            for p in sorted(scope): shutil.copy2(saved/p,p)
            verify_ux()
            assert set(dirty())==set(before)
            print("C4_RECONCILE_ROLLBACK_RESTORED",flush=True)
        raise
else:
    assert set(before)==set(ux)
    print("C4_ALREADY_ALIGNED",flush=True)
assert git("rev-parse","HEAD")==git("rev-parse","origin/main")==published
assert set(dirty())==set(ux)
verify_ux()
assert all(sha(p)==h for p,h in f["source_sha256"].items())
assert not git("diff","--cached","--name-only")
assert sha(archive)==m["archive_sha256"]
evidence=out/"quality-evidence"
shutil.copytree(report.parent,evidence,ignore=shutil.ignore_patterns("*.tmp"))
assert sha(evidence/"report.json")==sha(report)
for stage,row in q["stages"].items():
    assert sha(evidence/row["log"])==row["log_sha256"],stage
    if "junit_sha256" in row: assert sha(evidence/(stage+".xml"))==row["junit_sha256"],stage
for name,key in [("c4-exact-lab.xml","exact_lab_sha256"),("c4-exact-lab.log","exact_lab_log_sha256")]:
    shutil.copy2(prep/name,evidence/name); assert sha(evidence/name)==c[key]
r={"head":published,"branch":branch,"published_paths_verified":9,"dirty_paths":78,"ux_unchanged":78,"report_sha256":sha(report),"quality_stages":16,"publication_receipt_sha256":sha(receipt),"physical_contact":False,"physical_admission":"UNCHANGED","c4_status":"IN_PROGRESS","next":"H1 targeted physical qualification preparation, no admission without exact evidence"}
p=out/"reconcile.json";p.write_text(json.dumps(r,indent=2,sort_keys=True)+"\n")
print("C4_RECONCILE_PASS",json.dumps(r,sort_keys=True),sha(p),flush=True)
PY
git diff --check HEAD^ HEAD
