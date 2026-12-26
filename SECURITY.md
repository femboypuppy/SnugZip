# Security policy

Only the latest release gets fixes.

**Please don't open a public issue for a vulnerability.** Use
[Report a vulnerability](https://github.com/femboypuppy/SnugZip/security/advisories/new) on GitHub.
Tell us the version, the steps, and attach a sample archive if you can.

SnugZip uses the archive and encryption code of 7-Zip without changes. If the problem is also in the current official
[7-Zip](https://www.7-zip.org), please report it to the author of 7-Zip too, so that all users get the fix.

## Downloads

- Get SnugZip only from [GitHub Releases](https://github.com/femboypuppy/SnugZip/releases), and compare the file with `SHA256SUMS.txt`.
- The programs have no commercial code signature, so SmartScreen can show a warning.
- The Windows 11 context menu needs a signed package. Each build makes a new self-signed certificate and deletes its private key.
  If you keep that option in the installer, the certificate goes to "Trusted People" of the computer. Uninstall removes it.
  If you don't want it, turn the option off. The classic context menu still works.
