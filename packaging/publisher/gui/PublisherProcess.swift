import Foundation

/// Runs a bundled or system tool directly, draining both output streams even
/// when only the last lines are needed to explain a failure.
enum PublisherProcess {
    struct Result {
        let status: Int32
        let output: String
    }

    static func run(_ executable: URL, _ arguments: [String], input: Data? = nil, environment: [String: String]? = nil,
                    outputLimit: Int = 16_384, onOutput: ((String) -> Void)? = nil) throws -> Result {
        let command = Process()
        command.executableURL = executable
        command.arguments = arguments
        if let environment { command.environment = environment }

        // The small input is written while the read end is still owned by us.
        // This avoids both a full pipe and SIGPIPE if a tool exits immediately.
        let stdin = Pipe()
        defer { try? stdin.fileHandleForReading.close() }
        if let input = input {
            guard input.count <= 4096 else {
                throw NSError(domain: "LibertyLibraryStudio", code: 1, userInfo: [
                    NSLocalizedDescriptionKey: "Le texte transmis à l’outil est trop long."
                ])
            }
            try stdin.fileHandleForWriting.write(contentsOf: input)
        }
        try stdin.fileHandleForWriting.close()
        command.standardInput = stdin.fileHandleForReading

        let output = Pipe()
        defer { try? output.fileHandleForReading.close() }
        command.standardOutput = output.fileHandleForWriting
        command.standardError = output.fileHandleForWriting
        try command.run()
        try output.fileHandleForWriting.close()

        var tail = Data()
        let limit = max(16_384, outputLimit)
        do {
            while true {
                let chunk = output.fileHandleForReading.availableData
                if chunk.isEmpty { break }
                onOutput?(String(decoding: chunk, as: UTF8.self))
                tail.append(chunk)
                if tail.count > limit { tail.removeFirst(tail.count - limit) }
            }
        } catch {
            if command.isRunning { command.terminate() }
            command.waitUntilExit()
            throw error
        }
        command.waitUntilExit()
        return Result(status: command.terminationStatus, output: String(decoding: tail, as: UTF8.self))
    }
}
