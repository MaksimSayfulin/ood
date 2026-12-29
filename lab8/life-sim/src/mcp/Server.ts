import { McpServer } from '@modelcontextprotocol/sdk/server/mcp.js'
import { StdioServerTransport } from '@modelcontextprotocol/sdk/server/stdio.js'
import { WebSocketServer, type WebSocket } from 'ws'
import { z } from 'zod'

const WS_PORT = 8765
const REQUEST_TIMEOUT_MS = 5000

const wss = new WebSocketServer({ port: WS_PORT })
let browserSocket: WebSocket | null = null
let nextReqId = 1

const pending = new Map<
  string,
  { resolve: (val: unknown) => void; reject: (err: Error) => void; timer: NodeJS.Timeout }
>()

wss.on('connection', (ws) => {
  browserSocket = ws
  console.error('[MCP Bridge] Браузер подключён')

  ws.on('message', (raw) => {
    try {
      const msg = JSON.parse(raw.toString()) as {
        id: string
        result?: unknown
        error?: string
      }
      const entry = pending.get(msg.id)
      if (!entry) return
      clearTimeout(entry.timer)
      pending.delete(msg.id)

      if (msg.error) entry.reject(new Error(msg.error))
      else entry.resolve(msg.result)
    } catch (err) {
      console.error('[MCP Bridge] Ошибка парсинга ответа:', err)
    }
  })

  ws.on('close', () => {
    if (browserSocket === ws) browserSocket = null
    console.error('[MCP Bridge] Браузер отключён')
  })
})

function SendToBrowser(action: string, params: Record<string, unknown> = {}): Promise<unknown> {
  return new Promise((resolve, reject) => {
    if (!browserSocket || browserSocket.readyState !== 1) {
      reject(new Error('Вкладка с симулятором не подключена (открой приложение в браузере).'))
      return
    }

    const id = String(nextReqId++)
    const timer = setTimeout(() => {
      pending.delete(id)
      reject(new Error(`Таймаут ответа от браузера на команду "${action}"`))
    }, REQUEST_TIMEOUT_MS)

    pending.set(id, { resolve, reject, timer })
    browserSocket.send(JSON.stringify({ id, action, params }))
  })
}

function AsText(data: unknown) {
  return { content: [{ type: 'text' as const, text: JSON.stringify(data, null, 2) }] }
}

const server = new McpServer({
  name: 'ecs-life-simulator',
  version: '1.0.0',
})
server.registerTool(
  'get_world_state',
  {
    description:
      'Возвращает статистику мира, список всех компонентов, все зарегистрированные системы (включая ошибки lastError) и примеры сущностей.',
  },
  async () => AsText(await SendToBrowser('get_world_state')),
)

server.registerTool(
  'inspect_entity',
  {
    description: 'Показывает все компоненты и их текущие значения для конкретной сущности.',
    inputSchema: {
      entityId: z.number().int(),
    },
  },
  async ({ entityId }) => AsText(await SendToBrowser('inspect_entity', { entityId })),
)

server.registerTool(
  'mutate_components',
  {
    description:
      'Добавляет, обновляет (мерджит поля) или удаляет компоненты у конкретной сущности или у всех сущностей по ECS-запросу query. Можно изобретать любые новые компоненты.',
    inputSchema: {
      entityId: z.number().int().optional(),
      query: z
        .array(z.string())
        .optional()
        .describe('Список обязательных компонентов для выборки, напр. ["photosynthesis"]'),
      limit: z.number().int().positive().optional(),
      set: z.record(z.string(), z.unknown()).optional().describe('Компоненты для добавления/обновления'),
      remove: z.array(z.string()).optional().describe('Имена компонентов для удаления'),
    },
  },
  async (params) => AsText(await SendToBrowser('mutate_components', params)),
)

server.registerTool(
  'spawn_custom_entity',
  {
    description:
      'Создаёт новую сущность с произвольным набором компонентов (обязательно добавь position и renderable, чтобы она была видна).',
    inputSchema: {
      components: z.record(z.string(), z.unknown()),
    },
  },
  async ({ components }) => AsText(await SendToBrowser('spawn_custom_entity', { components })),
)

server.registerTool(
  'upsert_system',
  {
    description: [
      'Создаёт или перезаписывает динамическую ECS-систему в рантайме.',
      'Аргумент code — тело JS-функции, получающей объект ctx = { world, grid, rng, width, height, dt }.',
      'API world: world.Query(...names), world.GetComponent(id, name), world.AddComponent(id, name, data), world.HasComponent(id, name), world.RemoveComponent(id, name), world.CreateEntity(), world.DestroyEntity(id).',
      'API grid: grid.QueryRadius(world, x, y, radius, excludeId), grid.Insert(id, x, y), grid.Update(id, x, y), grid.Remove(id).',
      'API rng: rng.Range(min, max), rng.Chance(prob).',
      'При ошибке во время выполнения система автоматически отключается, а текст ошибки попадает в lastError (проверь через step_simulation или get_world_state).',
    ].join(' '),
    inputSchema: {
      name: z.string().min(1),
      order: z.number().default(45).describe('Порядок запуска (базовые системы идут с шагом 10..70)'),
      code: z.string().min(1),
    },
  },
  async (params) => AsText(await SendToBrowser('upsert_system', params)),
)

server.registerTool(
  'toggle_system',
  {
    description: 'Включает или выключает любую систему по имени.',
    inputSchema: {
      name: z.string(),
      enabled: z.boolean(),
    },
  },
  async (params) => AsText(await SendToBrowser('toggle_system', params)),
)

server.registerTool(
  'remove_system',
  {
    description: 'Удаляет ранее созданную динамическую систему.',
    inputSchema: {
      name: z.string(),
    },
  },
  async ({ name }) => AsText(await SendToBrowser('remove_system', { name })),
)

server.registerTool(
  'step_simulation',
  {
    description:
      'Прогоняет N шагов симуляции и возвращает статистику + статусы систем (удобно сразу проверять, не упала ли новая система).',
    inputSchema: {
      steps: z.number().int().min(1).max(200).default(1),
    },
  },
  async ({ steps }) => AsText(await SendToBrowser('step_simulation', { steps })),
)

const transport = new StdioServerTransport()
await server.connect(transport)
console.error(`[MCP Bridge] MCP-сервер запущен, WebSocket слушает ws://localhost:${WS_PORT}`)