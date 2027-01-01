# Map delivery and attribution

Newuser Atlas uses the CoMaps-based map distribution path and retains upstream map
attribution and notices. It is an independent application with its own name,
icon, OAuth identity, and storage.

## Request identification

Application-owned requests retain the AtlasFish HTTP identifier and report the build version. The source
kit also checks the pinned common libcurl and Qt download transports and applies
the corresponding `User-Agent` and `X-OM-AppVersion` values.

The guarded transformation verifies the Git pin and supported source preimages,
then records the resulting hashes. Mirror discovery, TLS settings, map data
versions and request bodies retain the existing transport behaviour. Compatible
mirrors are selected from metadata-service responses.

## Validation

Review `http-identity.json` and `cdn-audit.txt` for source-level evidence. Verify
actual metadata, world/regional map, delta, and redirect requests in an authorised
test setup. The record should cover outbound headers, mirror discovery and
service failures without collecting private credentials or journeys.

## Distribution

Authorisation from CoMaps to use its CDN is pending. Confirm permission
or an authorised map distribution path before releasing a build that relies on
shared CoMaps infrastructure. Preserve the applicable data, code and attribution
requirements. The [release checklist](release-readiness.md)
tracks this work alongside source completeness and package review.
