# Releasing varsculpt

This document describes the public release workflow. PyPI releases are
immutable: never reuse a version number after any file for that version has
been uploaded.

## One-time configuration

1. Create separate accounts on TestPyPI and PyPI and enable two-factor
   authentication.
2. In the GitHub repository, create environments named `testpypi` and `pypi`.
3. Require maintainer approval for the `pypi` environment. Restrict it to
   protected tags where repository policy allows it.
4. On TestPyPI, register a pending Trusted Publisher for:
   - owner: `glassbox-ml`
   - repository: `varsculpt`
   - workflow: `publish-pypi.yml`
   - environment: `testpypi`
   - project: `varsculpt`
5. Register the equivalent publisher on PyPI with environment `pypi`.

No `PYPI_API_TOKEN` or password is required in GitHub secrets.

## TestPyPI candidate

1. Confirm that the version in `pyproject.toml` is new.
2. Run `tools/build_and_test_all.sh` locally.
3. Push the release branch.
4. Open **Actions → Publish varsculpt → Run workflow** and select TestPyPI.
5. Download the workflow artifacts or install the candidate in a clean
   environment. TestPyPI does not mirror all dependencies, so use PyPI as the
   extra dependency index:

   ```bash
   python -m pip install \
     --index-url https://test.pypi.org/simple/ \
     --extra-index-url https://pypi.org/simple/ \
     varsculpt==0.1.0
   ```

6. Import `varsculpt`, check `varsculpt.__version__`, and run a small MDLP example.

## PyPI release

1. Merge the reviewed release preparation into `main`.
2. Create a GitHub Release with a tag exactly matching `v<version>`, for
   example `v0.1.0`, from the reviewed `main` commit.
3. The workflow verifies that tag and package versions match, builds wheels for
   supported platforms plus the source distribution, checks every artifact,
   and waits for approval in the `pypi` environment.
4. Approve only after all build jobs have succeeded.
5. Validate from a clean environment:

   ```bash
   python -m pip install varsculpt==0.1.0
   python -c "import varsculpt; print(varsculpt.__version__)"
   ```

## Version checklist

- `pyproject.toml` and `r-package/DESCRIPTION` use the intended version.
- Python, R and C++ tests pass.
- The sdist and wheels declare `Apache-2.0` and contain `LICENSE` and `NOTICE`.
- The R source package declares Apache License 2.0 and ships the same legal files.
- The sdist contains the CMake project, C++ core, headers and Python wrapper.
- Linux, macOS and Windows wheels pass their import smoke test.
- Release notes describe user-visible changes.
- The GitHub Release tag is `v<version>`.
