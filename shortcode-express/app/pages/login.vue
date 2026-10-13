<script setup lang="ts">
import { ShieldCheckIcon, ArrowLeftIcon, BuildingOffice2Icon, UserIcon, LockClosedIcon } from '@heroicons/vue/24/outline'
import type { User } from '~/../shared/types'

definePageMeta({ layout: 'public' })
useHead({ title: 'Sign in · ShortCode Express' })

const route = useRoute();
const { getBusinessAuth } = useAuth();

// --- ERP credential sign-in ------------------------------------------------
const loginForm = reactive({ accountName: '', userNameOrEmailAddress: '', password: '' })
const busy = ref(false)
const error = ref('')

// --- Google Authenticator (two-factor) step ----------------------------------
const twoFactor = ref(false)
const twoFactorMessage = ref('')
const code = ref('')
const rememberClient = ref(false)


const validateForm = () => {
  errors.value = { userNameOrEmailAddress: '', password: '' }
  let isValid = true

  if (!loginForm.value.userNameOrEmailAddress) {
    errors.value.userNameOrEmailAddress = 'Username or email is required'
    isValid = false
  } else if (loginForm.value.userNameOrEmailAddress.length < 3) {
    errors.value.userNameOrEmailAddress = 'Username must be at least 6 characters'
    isValid = false
  }

  if (!loginForm.value.password) {
    errors.value.password = 'Password is required'
    isValid = false
  } else if (loginForm.value.password.length < 6) {
    errors.value.password = 'Password must be at least 6 characters'
    isValid = false
  }

  return isValid
}

// Login handler
const handleLogin = async () => {
  if (!validateForm()) {
    return
  }

  isLoading.value = true;

  try {
        const loginResponse = await getBusinessAuth(loginForm.value);

        isLoading.value = false;

    } catch (error) {

      console.log(error)
      isLoading.value = false;
      showError.value = true;
      errorMessage.value = 'Invalid user name or password';


    }
    finally {
        isLoading.value = false;
     }
}

async function verifyCode() {
  await submit()
}

function backToCredentials() {
  twoFactor.value = false
  code.value = ''
  error.value = ''
}

// --- demo / offline member picker (kept for sandbox & offline demos) --------
const users = await useFetch<{ id: string; name: string; email: string; title: string; avatarHue: number }[]>('/api/auth/users')
const demoBusy = ref('')

async function pick(email: string) {
  demoBusy.value = email
  await demoLogin(email)
  navigateTo('/dashboard')
}
</script>

<template>
  <div class="flex min-h-screen items-center justify-center bg-gradient-to-br from-ink-950 via-ink-900 to-brand-900/60 px-4 py-10">
    <div class="w-full max-w-md">
      <div class="mb-8 text-center">
        <div class="mx-auto mb-4 flex h-14 w-14 items-center justify-center rounded-2xl bg-gradient-to-br from-brand-600 to-brand-400 shadow-xl shadow-brand-900/50">
          <svg viewBox="0 0 24 24" class="h-8 w-8 text-white" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round">
            <path d="M4 7h16M4 12h10M4 17h7" /><circle cx="18.5" cy="15.5" r="2.5" />
          </svg>
        </div>
        <h1 class="text-2xl font-bold text-white">Sign in to ShortCode Express</h1>
        <p class="mt-1 text-sm text-slate-400">Design, version and operate USSD services with ease.</p>
      </div>

      <div class="rounded-2xl bg-white p-6 shadow-2xl">
        <!-- STEP 1 — ERP credentials -->
        <form v-if="!twoFactor" class="space-y-4" @submit.prevent="submit">
          
          <label class="block">
            <span class="mb-2 flex items-center gap-1.5 text-xs font-semibold text-slate-600"><BuildingOffice2Icon class="h-3.5 w-3.5 text-slate-400" /> Workspace ID</span>
            <input v-model="loginForm.accountName" required placeholder="CediSave" autocomplete="organization"
              class="w-full rounded-xl border border-slate-200 px-3.5 py-2.5 text-sm outline-none focus:border-brand-500 focus:ring-2 focus:ring-brand-100" />
          </label>

          <label class="block">
            <span class="mb-2 flex items-center gap-1.5 text-xs font-semibold text-slate-600"><UserIcon class="h-3.5 w-3.5 text-slate-400" /> Username or email</span>
            <input v-model="loginForm.userNameOrEmailAddress" required placeholder="admin" autocomplete="username"
              class="w-full rounded-xl border border-slate-200 px-3.5 py-2.5 text-sm outline-none focus:border-brand-500 focus:ring-2 focus:ring-brand-100" />
          </label>

          <label class="block">
            <span class="mb-2 flex items-center gap-1.5 text-xs font-semibold text-slate-600"><LockClosedIcon class="h-3.5 w-3.5 text-slate-400" /> Password</span>
            <input v-model="loginForm.password" required type="password" placeholder="••••••••" autocomplete="current-password"
              class="w-full rounded-xl border border-slate-200 px-3.5 py-2.5 text-sm outline-none focus:border-brand-500 focus:ring-2 focus:ring-brand-100" />
          </label>

          <p v-if="error" class="rounded-lg bg-rose-50 px-3 py-2 text-xs font-medium text-rose-700 ring-1 ring-rose-100">{{ error }}</p>
          
          <button type="submit" :disabled="busy"
            class="flex w-full items-center justify-center gap-2 rounded-xl bg-brand-600 px-4 py-3 text-sm font-semibold text-white shadow-lg shadow-brand-200 transition hover:bg-brand-500 disabled:opacity-50">
            <svg v-if="busy" class="h-4 w-4 animate-spin" viewBox="0 0 24 24" fill="none"><circle cx="12" cy="12" r="10" stroke="currentColor" stroke-width="3" class="opacity-25" /><path d="M22 12a10 10 0 0 1-10 10" stroke="currentColor" stroke-width="3" /></svg>
            {{ busy ? 'Signing in…' : 'Sign in' }}
          </button>
 
        </form>

        <!-- STEP 2 — Google Authenticator code -->
        <form v-else class="space-y-4" @submit.prevent="verifyCode">
          <div class="rounded-xl bg-brand-50 p-4 ring-1 ring-brand-100">
            <div class="flex items-center gap-2.5">
              <span class="flex h-10 w-10 shrink-0 items-center justify-center rounded-xl bg-brand-600 text-white shadow-md"><ShieldCheckIcon class="h-5 w-5" /></span>
              <div>
                <div class="text-sm font-bold text-slate-900">Two-factor authentication</div>
                <div class="text-xs text-slate-500">{{ twoFactorMessage || 'Enter the 6-digit code from Google Authenticator' }}</div>
              </div>
            </div>
          </div>

          <label class="block text-center">
            <span class="mb-1.5 block text-xs font-semibold text-slate-600">Verification code</span>
            <input v-model="code" required inputmode="numeric" maxlength="6" placeholder="123456" autocomplete="one-time-code" autofocus
              class="mx-auto w-full max-w-[240px] rounded-xl border border-slate-200 px-4 py-3 text-center font-mono text-2xl font-extrabold tracking-[0.5em] outline-none focus:border-brand-500 focus:ring-2 focus:ring-brand-100" />
            <span class="mt-1.5 block text-[11px] text-slate-400">Open Google Authenticator on your phone</span>
          </label>

          <label class="flex items-center justify-center gap-2 text-xs text-slate-600">
            <input v-model="rememberClient" type="checkbox" class="h-4 w-4 rounded border-slate-300 text-brand-600 focus:ring-brand-300" />
            Trust this device for 30 days
          </label>

          <p v-if="error" class="rounded-lg bg-rose-50 px-3 py-2 text-xs font-medium text-rose-700 ring-1 ring-rose-100">{{ error }}</p>

          <button type="submit" :disabled="busy || code.replace(/\D/g, '').length !== 6"
            class="flex w-full items-center justify-center gap-2 rounded-xl bg-brand-600 px-4 py-3 text-sm font-semibold text-white shadow-lg shadow-brand-200 transition hover:bg-brand-500 disabled:opacity-50">
            <svg v-if="busy" class="h-4 w-4 animate-spin" viewBox="0 0 24 24" fill="none"><circle cx="12" cy="12" r="10" stroke="currentColor" stroke-width="3" class="opacity-25" /><path d="M22 12a10 10 0 0 1-10 10" stroke="currentColor" stroke-width="3" /></svg>
            {{ busy ? 'Verifying…' : 'Verify &amp; sign in' }}
          </button>

          <button type="button" class="flex w-full items-center justify-center gap-1.5 text-xs font-semibold text-slate-500 hover:text-slate-700" @click="backToCredentials">
            <ArrowLeftIcon class="h-3.5 w-3.5" /> Use different credentials
          </button>
        </form>

        <div class="mt-5 border-t border-slate-100 pt-4">
          <p class="text-center text-xs text-slate-500">
            New here?
            <NuxtLink to="/signup" class="font-semibold text-brand-600 hover:underline">Create a workspace →</NuxtLink>
          </p>
        </div>
      </div>

      
    </div>
  </div>
</template>
