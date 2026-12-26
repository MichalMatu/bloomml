set -eu
.venv/bin/python -u - <<'PY'
from pathlib import Path
import hashlib,json,subprocess,shutil,tarfile
def sha(p):
    with Path(p).open("rb") as f: return hashlib.file_digest(f,"sha256").hexdigest()
root=Path.cwd()
base="76789f7b6676e9bc0a956f94d3add1686cf39005"
published="81cf25415bd0c06944dce78d0bb80c9bcf7860ef"
prep=root/"build/bloomml-p1-publication-20261212-v1"
index=prep/"publication_scope.json"
checkpoint=root/"build/bloomml-p1-diagnostics-docs-20261212-v1/scope_after.json"
post=prep/"post_format_scope.json"
assert sha(index)=="59d66b55c2936b19aca0a41c3aa6e35d7775c3d4e3fe0454cb9355a003528b3d"
assert sha(checkpoint)=="d4d80e5fdf729bc1c10846e64e1afdcd8678b1352b7411583ca4df715897b947"
assert sha(post)=="95a35cf276a92308e33efb98cc43777cdb82ffe048a02ed7bfae77f3a5a3a1ad"
m=json.loads(index.read_text()); c=json.loads(checkpoint.read_text()); f=json.loads(post.read_text())
ux=m["ux"]; scope=set(m["paths"]); hashes=c["changed_sha256"]; wt=Path(m["worktree"])
assert len(ux)==78 and len(scope)==16 and not scope&set(ux)
assert m["base"]==c["head"]==base and f["head"]==published and set(f["paths"])==scope==set(hashes)
assert hashes==m["before_format_sha256"]
def git(*a,cwd=root): return subprocess.check_output(["git",*a],cwd=cwd,text=True).strip()
def dirty():
    es=[e for e in subprocess.check_output(["git","status","--porcelain=v1","-z","--untracked-files=all"],cwd=root).split(b"\0") if e]
    assert all(e[:2] in (b" M",b"??") for e in es),"Unexpected staging/conflict/delete; no cleanup"
    return {e[3:].decode():e[:2].decode() for e in es}
def verify_ux(): assert all(Path(p).is_file() and not Path(p).is_symlink() and sha(p)==h for p,h in ux.items()),"UX mismatch"
verify_ux()
assert git("rev-parse","HEAD",cwd=wt)==published
assert not git("status","--porcelain","--untracked-files=all",cwd=wt)
assert git("ls-remote","--heads","origin","refs/heads/main").split()[0]==published
assert git("rev-parse",published+"^")==base
assert set(git("diff","--name-only",base,published).splitlines())==scope
assert all(sha(wt/p)==h for p,h in f["source_sha256"].items())
report=wt/"build/quality-527e3e58acbc49fe97c6af021c52ccc9/report.json"
assert sha(report)=="811603757f27680d123d96ad425f462fa24068d29703915ed47ab805165e95dc"
q=json.loads(report.read_text())
assert q["decision"]=="PASS" and q["source"]==q["source_after"] and not q["source"]["dirty"]
assert len(q["stages"])==16 and all(r["status"]=="PASS" for r in q["stages"].values())
assert q["source"]["sha"]==published
lab=prep/"p1-exact-lab.json"
assert sha(lab)=="31ec98a34ae2c2131f8c3335020406c8003d672232ed2b0467867d67e8e9c9e1"
l=json.loads(lab.read_text())
assert l["head"]==published and l["decision"]=="PASS" and l["suites"]==2
assert sha(prep/"p1-exact-lab.xml")==l["junit_sha256"] and sha(prep/"p1-exact-lab.log")==l["log_sha256"]
for stage,row in q["stages"].items():
    assert sha(report.parent/row["log"])==row["log_sha256"],stage
    if "junit_sha256" in row:
        assert sha(report.parent/(stage+".xml"))==row["junit_sha256"],stage
archive="reports/ml/c3d_offline_20261212/research_recovery.tar.gz"
assert sha(archive)==sha(wt/archive)==m["archive_sha256"]
head=git("rev-parse","HEAD")
branch=git("branch","--show-current")
assert branch=="agent-work" and head in (base,published)
before=dirty()
out=root/"build/bloomml-p1-post-publication-reconcile-20261212-v1"
out.mkdir(exist_ok=False)
# Retain original exact P1 bytes before changing only the now-published paths.
if head==base:
    assert set(before)==set(ux)|scope
    assert all(sha(p)==h and Path(p).is_file() and not Path(p).is_symlink() for p,h in hashes.items())
    saved=out/"original"
    for p in sorted(scope):
        target=saved/p
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(p,target)
        assert sha(target)==hashes[p]
    bundle=out/"pre_sync_p1_sources.tar.gz"
    with tarfile.open(bundle,"w:gz") as t:
        for p in sorted(scope): t.add(saved/p,arcname=p,recursive=False)
    with tarfile.open(bundle) as t:
        assert set(t.getnames())==scope
        for p in scope: assert hashlib.sha256(t.extractfile(p).read()).hexdigest()==hashes[p]
    (out/"pre_sync.json").write_text(json.dumps({"head":head,"scope_sha256":hashes,"ux_sha256":ux,"backup_sha256":sha(bundle)},indent=2,sort_keys=True)+"\n")
    print("P1_RECONCILE_BACKUP_PASS",json.dumps({"paths":16,"sha256":sha(bundle)}),flush=True)
    subprocess.run(["git","fetch","origin","main"],check=True)
    assert git("rev-parse","origin/main")==published
    try:
        # Exact byte backups are verified; no reset, stash, broad cleanup, or UX mutation.
        for p in sorted(scope):
            assert sha(p)==hashes[p]
            if before[p]=="??":
                Path(p).unlink()
            else:
                assert before[p]==" M"
                Path(p).write_bytes(subprocess.check_output(["git","show",base+":"+p]))
        assert set(dirty())==set(ux)
        verify_ux()
        subprocess.run(["git","merge","--ff-only",published],check=True)
    except BaseException:
        if git("rev-parse","HEAD")==base:
            for p in sorted(scope): shutil.copy2(saved/p,p)
            verify_ux()
            assert set(dirty())==set(before)
            print("P1_RECONCILE_ROLLBACK_RESTORED",flush=True)
        raise
else:
    assert set(before)==set(ux)
    print("P1_RECONCILE_ALREADY_ALIGNED",flush=True)
assert git("rev-parse","HEAD")==git("rev-parse","origin/main")==published
assert set(dirty())==set(ux)
verify_ux()
assert all(sha(p)==h for p,h in f["source_sha256"].items())
assert not git("diff","--cached","--name-only")
assert sha(archive)==m["archive_sha256"]
# Preserve exact report and logs in separate recovery storage; no test rerun.
receipts=out/"quality-evidence"
shutil.copytree(report.parent,receipts,ignore=shutil.ignore_patterns("*.tmp"))
assert sha(receipts/"report.json")==sha(report)
for stage,row in q["stages"].items():
    assert sha(receipts/row["log"])==row["log_sha256"],stage
    if "junit_sha256" in row:
        assert sha(receipts/(stage+".xml"))==row["junit_sha256"],stage
for name in ("p1-exact-lab.json","p1-exact-lab.xml","p1-exact-lab.log"):
    shutil.copy2(prep/name,receipts/name)
    assert sha(prep/name)==sha(receipts/name)
handoff={"exact_lab":l,"schema":"bloomml-p1-closeout-v1","base":base,"published":published,"scope":len(scope),"ux_unchanged":len(ux),"dirty_paths":len(dirty()),"quality_report_sha256":sha(report),"quality_report":q,"research_archive_sha256":m["archive_sha256"],"qualification":"HOLD","final_used":False,"hardware_used":False,"python_contract":"3.11","python_observed":"3.13.9","coverage":"NOT_MEASURED","status":"PUBLISHED_SOFTWARE_GATE_PASS; P1_RECONCILED_PENDING_FINAL_VERIFICATION","next":"coordinator review; no C4 or new research"}
(out/"closeout.json").write_text(json.dumps(handoff,indent=2,sort_keys=True)+"\n")
print("P1_POST_RECONCILE_PASS",json.dumps({"head":published,"branch":branch,"published_paths_verified":16,"dirty_paths":len(dirty()),"ux_unchanged":78,"report_sha256":sha(report),"closeout_sha256":sha(out/"closeout.json"),"qualification":"HOLD","final_used":False,"hardware_used":False,"python_contract":"3.11","python_observed":"3.13.9","coverage":"NOT_MEASURED"}),flush=True)

PY
git diff --check HEAD^ HEAD
