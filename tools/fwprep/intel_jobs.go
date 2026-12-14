// SPDX-License-Identifier: GPL-3.0-or-later

// Apfelkern: jobs that pruneMacLaunchd takes out and an Intel root needs.
package main

import (
	"fmt"
	"os"
	"path/filepath"

	"github.com/blacktop/go-plist"
)

// The daemons that an Intel root keeps. The value is the key of the job in the cache of
// launchd, which is also the path of its file.
//
// mobileassetd downloads assets. Xcode gets a simulator runtime through it
// (xcodebuild -downloadPlatform iOS). Without the daemon the download fails at once.
var intelKeptDaemons = map[string]string{
	"com.apple.mobileassetd": "/System/Library/LaunchDaemons/com.apple.mobileassetd.plist",
}

// The agents that an Intel root does not run. The value is the key of the job in the cache
// of launchd, which is also the path of its file.
//
// Each one ends at its start, because the daemon of its hardware does not run
// (macDisabledDaemons: wifid, bluetoothd). A client calls its Mach service again, and launchd
// starts it every 10 seconds without end.
var intelDisabledAgents = map[string]string{
	"com.apple.wifi.WiFiAgent":        "/System/Library/LaunchAgents/com.apple.wifi.WiFiAgent.plist",
	"com.apple.BTServer.cloudpairing": "/System/Library/LaunchAgents/com.apple.cloudpaird.plist",
}

// keepIntelJobs puts the jobs of intelKeptDaemons back: into the cache of launchd from the
// copy that pruneMacLaunchd kept, and into the folder of the job files. It takes the jobs of
// intelDisabledAgents out of both. A second run changes nothing.
func keepIntelJobs(root string) error {
	cachePath := filepath.Join(root, "System/Library/xpc/launchd.plist")
	read := func(path string) (map[string]any, error) {
		raw, err := os.ReadFile(path)
		if err != nil {
			return nil, err
		}
		var doc map[string]any
		if _, err := plist.Unmarshal(raw, &doc); err != nil {
			return nil, fmt.Errorf("%s: %w", path, err)
		}
		return doc, nil
	}
	orig, err := read(cachePath + ".orig")
	if os.IsNotExist(err) {
		return nil // pruneMacLaunchd did not run on this root
	}
	if err != nil {
		return err
	}
	cache, err := read(cachePath)
	if err != nil {
		return err
	}
	origJobs, _ := orig["LaunchDaemons"].(map[string]any)
	jobs, _ := cache["LaunchDaemons"].(map[string]any)
	if origJobs == nil || jobs == nil {
		return fmt.Errorf("%s has no LaunchDaemons", cachePath)
	}
	changed := false
	for _, key := range intelKeptDaemons {
		job, ok := origJobs[key]
		if !ok {
			continue
		}
		if _, have := jobs[key]; !have {
			jobs[key] = job
			changed = true
		}
		file := filepath.Join(root, key)
		if _, err := os.Stat(file); os.IsNotExist(err) {
			b, err := plist.Marshal(job, plist.XMLFormat)
			if err != nil {
				return err
			}
			if err := os.WriteFile(file, b, 0o444); err != nil {
				return err
			}
		}
	}
	for _, key := range intelDisabledAgents {
		if _, have := jobs[key]; have {
			delete(jobs, key)
			changed = true
		}
		if err := os.Remove(filepath.Join(root, key)); err != nil && !os.IsNotExist(err) {
			return err
		}
	}
	if !changed {
		return nil
	}
	raw, err := plist.Marshal(cache, plist.BinaryFormat)
	if err != nil {
		return err
	}
	os.Chmod(cachePath, 0o644)
	if err := writeFileAtomic(cachePath, raw); err != nil {
		return err
	}
	return os.Chmod(cachePath, 0o444)
}
