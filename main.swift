import AppKit
import ApplicationServices

func showPanel(notifications: Bool = false) {
    // Physical N or C with the Globe/Fn flag, independent of keyboard layout.
    for down in [true, false] {
        guard let event = CGEvent(keyboardEventSource: nil, virtualKey: notifications ? 45 : 8, keyDown: down) else { return }
        event.flags = .maskSecondaryFn
        event.post(tap: .cghidEventTap)
    }
}

import SwiftUI
import ServiceManagement

final class Controller: NSObject, NSApplicationDelegate, NSWindowDelegate, ObservableObject {
    private let defaults = UserDefaults.standard
    private var window: NSWindow?
    private var item: NSStatusItem?
    private var running = false
    @Published private(set) var notificationConflict = false
    // Require explicit opt-in after the experimental builds.
    private static let betaKey = "reduceCursorJumpsBeta"
    @Published var reduceJump = UserDefaults.standard.bool(forKey: Controller.betaKey) {
        didSet {
            defaults.set(reduceJump, forKey: Controller.betaKey)
            setReduceJump(reduceJump ? 1 : 0)
        }
    }
    @Published var moveNotifications = UserDefaults.standard.bool(forKey: "moveNotifications") {
        didSet { defaults.set(moveNotifications, forKey: "moveNotifications"); refresh() }
    }
    private var permissionTimer: Timer?
    @Published private(set) var needsAccess = false
    @Published var problem: Int32?
    @Published var login = SMAppService.mainApp.status
    @Published var loginError: Int?
    @Published var edge = UserDefaults.standard.object(forKey: "edge") as? Int ?? 2 {
        didSet { defaults.set(edge, forKey: "edge"); refresh() }
    }
    @Published var menu = UserDefaults.standard.bool(forKey: "menu") {
        didSet { defaults.set(menu, forKey: "menu"); updateMenu() }
    }
    @Published var dock = UserDefaults.standard.bool(forKey: "dock") {
        didSet { defaults.set(dock, forKey: "dock"); updateDock() }
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        setReduceJump(reduceJump ? 1 : 0)
        updateDock()
        updateMenu()
        refresh()
        if !defaults.bool(forKey: "introduced") || problem != nil {
            show()
            defaults.set(true, forKey: "introduced")
        }
    }

    func refresh() {
        let trackpad = UserDefaults(suiteName: "com.apple.AppleMultitouchTrackpad")
        let setting = trackpad?.object(forKey: "TrackpadTwoFingerFromRightEdgeSwipeGesture") as? NSNumber
        notificationConflict = setting?.boolValue ?? true
        login = SMAppService.mainApp.status
        needsAccess = !AXIsProcessTrusted()
        if needsAccess {
            if window?.isVisible == true { watchPermission() }
            problem = 0
            return
        }
        stopWatching()
        let mask = edge == 2 && moveNotifications ? 3 : edge
        setEdges(Int32(mask))
        if !running {
            let code = listenForSwipe { side in
                let notifications = side == 1 && controller.edge == 2 && controller.moveNotifications
                guard notifications || controller.edge & Int(side) != 0 else { return }
                showPanel(notifications: notifications)
            }
            guard code == 0 else {
                problem = code
                return
            }
            running = true
        }
        problem = nil
    }

    private func watchPermission() {
        guard needsAccess, permissionTimer == nil else { return }
        permissionTimer = Timer.scheduledTimer(withTimeInterval: 0.75, repeats: true) { [weak self] _ in
            if AXIsProcessTrusted() { self?.refresh() }
        }
    }

    private func stopWatching() {
        permissionTimer?.invalidate()
        permissionTimer = nil
    }

    func windowWillClose(_ notification: Notification) { stopWatching() }
    func windowDidMiniaturize(_ notification: Notification) { stopWatching() }
    func windowDidDeminiaturize(_ notification: Notification) { refresh() }

    func setLogin(_ enabled: Bool) {
        loginError = nil
        do {
            if enabled { try SMAppService.mainApp.register() }
            else { try SMAppService.mainApp.unregister() }
        } catch { loginError = (error as NSError).code }
        login = SMAppService.mainApp.status
    }

    private func updateDock() {
        NSApp.setActivationPolicy(dock ? .regular : .accessory)
        if window?.isVisible == true { show() }
    }

    private func updateMenu() {
        if let item { NSStatusBar.system.removeStatusItem(item); self.item = nil }
        guard menu else { return }
        let status = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        status.button?.image = NSImage(named: "MenuTemplate")
        status.button?.image?.isTemplate = true
        status.button?.setAccessibilityLabel("Swipe to Control")
        status.button?.target = self
        status.button?.action = #selector(show)
        item = status
    }

    @objc func show() {
        if window == nil {
            let panel = NSWindow(contentViewController: NSHostingController(rootView: SettingsView(model: self)))
            panel.styleMask = [.titled, .closable, .miniaturizable]
            panel.delegate = self
            panel.title = "Swipe to Control"
            panel.isReleasedWhenClosed = false
            panel.center()
            window = panel
        }
        refresh()
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
        watchPermission()
    }

    func applicationDidBecomeActive(_ notification: Notification) { refresh() }
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows flag: Bool) -> Bool {
        show()
        return false
    }
    func applicationWillTerminate(_ notification: Notification) {
        flushScroll()
    }
}

let app = NSApplication.shared
let controller = Controller()
app.delegate = controller
app.run()
